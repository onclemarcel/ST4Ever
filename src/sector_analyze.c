/*
 * sector_analyze.c - ST4Ever sector fingerprint engine
 *
 * Implements feature extraction and cosine-similarity classification
 * for 512-byte Atari ST disk sectors.
 *
 * Feature computation strategy:
 *   - Structural features (BPB, FAT, directory) use byte-level parsing
 *   - Entropy uses a 256-bin histogram + Shannon formula
 *   - Opcode features use disasm_one() (UC11-14) for a forward scan
 *   - HW address features use raw byte-pattern scan
 *   - Demo features use specific byte signatures
 *
 * Weighted cosine similarity: each feature dimension is pre-scaled
 * by a static weight array before the dot product is computed.
 */

#include "sector_analyze.h"
#include "disassemble.h"
#include "trace.h"

#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* ------------------------------------------------------------------
 * Feature weights  (indexed by position in sector_features_t)
 * Higher weight = more discriminating for classification.
 * ------------------------------------------------------------------ */

static const float g_weights[SA_FEATURE_DIM] =
{
    8.0f,  /* fBpbValid        */
    8.0f,  /* fWd1772Bootable  */
    9.0f,  /* fFatPattern      */
    6.0f,  /* fDirDensity      */
    3.0f,  /* fEntropy         */
    6.0f,  /* fZeroRuns        */
    7.0f,  /* fE5Runs          */
    6.0f,  /* fFfRuns          */
    3.0f,  /* fAsciiRatio      */
    4.0f,  /* fRepeating       */
    6.0f,  /* fOpcodeDensity   */
    5.0f,  /* fWordAlignRatio  */
    5.0f,  /* fBranchDensity   */
    5.0f,  /* fRelBranchValid  */
    5.0f,  /* fHwImmediate     */
    7.0f,  /* fHwInContext     */
    6.0f,  /* fTimingLoops     */
    8.0f,  /* fVblInstall      */
    6.0f,  /* fSinusProfile    */
    6.0f,  /* fGraphicsPattern */
    7.0f,  /* fPackerEntropy   */
    7.0f,  /* fYmAccess        */
    7.0f,  /* fVideoAccess     */
    6.0f   /* fFdcAccess       */
};

/* ------------------------------------------------------------------
 * Internal helpers — feature computations
 * ------------------------------------------------------------------ */

/*
 * feat_bpb_valid() - Score BPB structural validity.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   1.0f if BPS/SPC/NFAT/total-sectors/SPT/heads all fall within the
 *   valid ATARI ST ranges, 0.0f otherwise.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]22, structural STEP)
 *   tested via uc24a_test_feat_structural() (all-zero -> 0.0) and
 *   uc24a_test_whatisit_bootsector() (valid BPB -> 1.0, requires
 *   gitignored fixture)
 */
static float feat_bpb_valid(const st_u8_t *p)
{
    /* -- [SAN]1. STEP: 6 BPB field-range checks (BPS/SPC/
     * NFAT/TS/SPT/HDS) -- */
    st_u16_t uiBps  = (st_u16_t)(p[0x0B] | ((st_u16_t)p[0x0C] << 8));
    st_u8_t  uiSpc  = p[0x0D];
    st_u8_t  uiNFat = p[0x10];
    st_u16_t uiTs   = (st_u16_t)(p[0x13] | ((st_u16_t)p[0x14] << 8));
    st_u16_t uiSpt  = (st_u16_t)(p[0x18] | ((st_u16_t)p[0x19] << 8));
    st_u16_t uiHds  = (st_u16_t)(p[0x1A] | ((st_u16_t)p[0x1B] << 8));

    if (uiBps != 512)                        return 0.0f;
    if (uiSpc != 1 && uiSpc != 2)           return 0.0f;
    if (uiNFat < 1 || uiNFat > 2)           return 0.0f;
    if (uiTs < 720  || uiTs  > 1440)        return 0.0f;
    if (uiSpt < 8   || uiSpt > 11)          return 0.0f;
    if (uiHds < 1   || uiHds > 2)           return 0.0f;
    return 1.0f;
}

/*
 * feat_wd1772_bootable() - Score the WD1772 boot checksum criterion.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   1.0f iff the sum of the 256 big-endian 16-bit words in the
 *   sector equals 0x1234 mod 0x10000, 0.0f otherwise.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]22, structural STEP)
 *   tested via uc24a_test_whatisit_bootsector() (checksum 0x1235 ->
 *   0.0, requires gitignored fixture)
 */
static float feat_wd1772_bootable(const st_u8_t *p)
{
    /* -- [SAN]2. STEP: sum 256 BE words, must equal
     * 0x1234 -- */
    st_u32_t uiSum = 0u;
    int      i;

    for (i = 0; i < 256; i++)
        uiSum += ((st_u32_t)p[i * 2] << 8) | (st_u32_t)p[i * 2 + 1];
    return ((uiSum & 0xFFFFu) == 0x1234u) ? 1.0f : 0.0f;
}

/*
 * feat_fat_pattern() - Score the FAT12 media-descriptor header
 *                       pattern.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   1.0f iff byte 0 is a valid FAT12 media descriptor (>= 0xF0) and
 *   bytes 1-2 are the mandatory 0xFF 0xFF EOC nibbles, 0.0f
 *   otherwise.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]22, structural STEP)
 *   tested via uc24a_test_feat_structural()
 */
static float feat_fat_pattern(const st_u8_t *p)
{
    /* FAT12: byte 0 = media descriptor (0xF0-0xFF),
     * bytes 1-2 = 0xFF 0xFF (cluster 0 EOC nibbles) */
    /* -- [SAN]3. STEP: detect FAT12 media byte + FF FF
     * EOC chain header -- */
    if (p[0] >= 0xF0u && p[1] == 0xFFu && p[2] == 0xFFu)
        return 1.0f;
    return 0.0f;
}

/*
 * feat_dir_density() - Score the fraction of 32-byte slots in the
 *                       sector that look like valid FAT12 directory
 *                       entries.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   Ratio [0.0, 1.0] of the 16 slots that are either an end-marker/
 *   deleted/dot entry, or have a printable name and a valid
 *   attribute byte.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]22, structural STEP)
 *   tested via uc24a_test_feat_structural()
 */
static float feat_dir_density(const st_u8_t *p)
{
    int iValid = 0;
    int iTotal = (int)(SA_SECTOR_SIZE / 32u);
    int i, j;

    /* -- [SAN]4. STEP: scan 16x32-byte dir slots for
     * valid-entry ratio -- */
    for (i = 0; i < iTotal; i++)
    {
        const st_u8_t *pE    = p + i * 32;
        st_u8_t        uiF   = pE[0];
        st_u8_t        uiA   = pE[11];

        /* End-marker, deleted, or dot-entry are valid dir positions */
        if (uiF == 0x00u || uiF == 0xE5u || uiF == 0x05u)
        {
            iValid++;
            continue;
        }
        /* Otherwise: name chars 0-10 must be printable + attribute valid */
        {
            int bNameOk = 1;
            for (j = 0; j < 11 && bNameOk; j++)
            {
                st_u8_t c = pE[j];
                bNameOk = (c >= 0x20u && c <= 0x7Eu);
            }
            if (bNameOk && (uiA & 0xC0u) == 0u)
                iValid++;
        }
    }
    return (float)iValid / (float)iTotal;
}

/*
 * feat_entropy() - Compute the normalized Shannon entropy of the
 *                   sector's byte distribution.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   Entropy in [0.0, 1.0]: 256-bin histogram Shannon entropy (bits)
 *   divided by 8 (the max possible for a byte).
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]23, byte-distribution STEP)
 *   tested via uc24a_test_feat_byte_distribution()
 */
static float feat_entropy(const st_u8_t *p)
{
    int   aHist[256];
    float fH = 0.0f;
    int   i;

    /* -- [SAN]5. STEP: Shannon entropy over 256-bin
     * histogram, /8 normalized -- */
    memset(aHist, 0, sizeof(aHist));
    for (i = 0; i < (int)SA_SECTOR_SIZE; i++)
        aHist[p[i]]++;

    for (i = 0; i < 256; i++)
    {
        if (aHist[i] == 0) continue;
        {
            float fPi = (float)aHist[i] / (float)SA_SECTOR_SIZE;
            fH -= fPi * (logf(fPi) / 0.693147f); /* log2(x)=ln(x)/ln(2) */
        }
    }
    return fH / 8.0f;
}

/*
 * feat_byte_ratio() - Compute the ratio of bytes equal to a given
 *                      value.
 *
 * Parameters:
 *   p     [in] : 512-byte sector buffer.
 *   uiVal [in] : byte value to count.
 *
 * Returns:
 *   Ratio [0.0, 1.0] of bytes in the sector equal to uiVal.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]23, byte-distribution STEP) -
 *   fZeroRuns/fE5Runs/fFfRuns, tested via
 *   uc24a_test_feat_structural()/uc24a_test_feat_byte_distribution()
 */
static float feat_byte_ratio(const st_u8_t *p, st_u8_t uiVal)
{
    int iCount = 0, i;
    /* -- [SAN]6. STEP: ratio of bytes == uiVal (shared
     * Zero/E5/Ff runs) -- */
    for (i = 0; i < (int)SA_SECTOR_SIZE; i++)
        if (p[i] == uiVal) iCount++;
    return (float)iCount / (float)SA_SECTOR_SIZE;
}

/*
 * feat_ascii_ratio() - Compute the ratio of printable ASCII bytes.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   Ratio [0.0, 1.0] of bytes in [0x20, 0x7E].
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]23, byte-distribution STEP)
 *   tested via uc24a_test_feat_byte_distribution()
 */
static float feat_ascii_ratio(const st_u8_t *p)
{
    int iCount = 0, i;
    /* -- [SAN]7. STEP: ratio of printable ASCII bytes
     * [0x20..0x7E] -- */
    for (i = 0; i < (int)SA_SECTOR_SIZE; i++)
        if (p[i] >= 0x20u && p[i] <= 0x7Eu) iCount++;
    return (float)iCount / (float)SA_SECTOR_SIZE;
}

/*
 * feat_repeating() - Compute the dominant-byte frequency ratio.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   Ratio [0.0, 1.0] of the most frequent byte value's occurrence
 *   count over the sector size (1.0 for a sector filled with a
 *   single repeated byte).
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]23, byte-distribution STEP)
 *   tested via uc24a_test_feat_structural()/
 *   uc24a_test_feat_byte_distribution()
 */
static float feat_repeating(const st_u8_t *p)
{
    int aHist[256];
    int iMax = 0, i;

    /* -- [SAN]8. STEP: dominant-byte histogram max /
     * sector size -- */
    memset(aHist, 0, sizeof(aHist));
    for (i = 0; i < (int)SA_SECTOR_SIZE; i++)
        aHist[p[i]]++;
    for (i = 0; i < 256; i++)
        if (aHist[i] > iMax) iMax = aHist[i];
    return (float)iMax / (float)SA_SECTOR_SIZE;
}

/*
 * opcode_fwd_scan() - Forward-decode the sector as 68000 code from
 *                      offset 0, counting instructions and branches.
 *
 * Parameters:
 *   p                 [in]  : 512-byte sector buffer.
 *   uiBase            [in]  : LBA-derived address of this sector
 *                              (used for branch target resolution).
 *   piInstrs          [out] : number of valid instructions decoded.
 *   piBranches        [out] : number of those that are branch
 *                              mnemonics (B*, J*).
 *   piRelBranchValid  [out] : number of those branches whose target
 *                              lands inside the sector.
 *
 * Returns:
 *   Number of bytes covered by valid decoded instructions before the
 *   first invalid/zero-length one (or end of sector).
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]24, code-analysis STEP) -
 *   fOpcodeDensity/fBranchDensity/fRelBranchValid, tested via
 *   uc24a_test_feat_code_analysis()
 */
static size_t opcode_fwd_scan(const st_u8_t *p, st_u32_t uiBase,
                               int *piInstrs, int *piBranches,
                               int *piRelBranchValid)
{
    disasm_result_t tR;
    size_t          uiPos     = 0u;
    size_t          uiCovered = 0u;
    int             iInstrs   = 0;
    int             iBranches = 0;
    int             iRelOk    = 0;

    *piInstrs        = 0;
    *piBranches      = 0;
    *piRelBranchValid = 0;

    /* -- [SAN]9. STEP: forward-decode loop, stops at
     * first invalid opcode -- */
    while (uiPos + 2u <= SA_SECTOR_SIZE)
    {
        disasm_one(p + uiPos, SA_SECTOR_SIZE - uiPos,
                   uiBase + (st_u32_t)uiPos, &tR);

        if (!tR.bValid || tR.iWordCount <= 0)
            break;

        uiCovered += (size_t)tR.iWordCount * 2u;
        uiPos     += (size_t)tR.iWordCount * 2u;
        iInstrs++;

        /* -- [SAN]10. DISPATCH BRANCH: detect branch
         * mnemonics (B*, J*), decode offset -- */
        {
            const char *sz = tR.szMnemonic;
            if ((sz[0] == 'B' && sz[1] != 'T' && sz[1] != 'C' &&
                 sz[1] != 'S' && sz[1] != 'I') ||
                sz[0] == 'J')  /* JMP / JSR count as branches too */
            {
                iBranches++;
                /* Check if branch target is within sector */
                if (tR.iWordCount == 1 || tR.iWordCount == 2)
                {
                    /* Relative offset is in the low byte (short) or
                     * the second word (word-length) */
                    st_i32_t iOff = 0;
                    if (tR.iWordCount == 1)
                    {
                        /* short branch: bits 7:0 of opcode word */
                        iOff = (st_i32_t)(st_i8_t)(tR.auWords[0] & 0xFFu);
                    }
                    else
                    {
                        /* word branch */
                        iOff = (st_i32_t)(st_i16_t)tR.auWords[1];
                    }
                    /* -- [SAN]11. STEP: branch target is
                     * valid only if inside this sector -- */
                    st_i32_t iTarget = (st_i32_t)uiPos + iOff;
                    if (iTarget >= 0 && iTarget < (st_i32_t)SA_SECTOR_SIZE)
                        iRelOk++;
                }
            }
        }
    }

    *piInstrs         = iInstrs;
    *piBranches       = iBranches;
    *piRelBranchValid = iRelOk;
    return uiCovered;
}

/*
 * feat_word_align_ratio() - Score how many even byte-offsets decode
 *                            as a valid opcode independently of the
 *                            forward-scan chain.
 *
 * Parameters:
 *   p      [in] : 512-byte sector buffer.
 *   uiBase [in] : LBA-derived address of this sector.
 *
 * Returns:
 *   Ratio [0.0, 1.0] of the 256 even offsets (0, 2, 4 .. 510) whose
 *   first word alone decodes as a valid instruction.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]24, code-analysis STEP)
 *   tested via uc24a_test_feat_code_analysis()
 */
static float feat_word_align_ratio(const st_u8_t *p, st_u32_t uiBase)
{
    disasm_result_t tR;
    int             iValid = 0;
    size_t          uiPos;

    /* -- [SAN]12. STEP: count even offsets whose first
     * word is a valid opcode -- */
    for (uiPos = 0u; uiPos + 2u <= SA_SECTOR_SIZE; uiPos += 2u)
    {
        disasm_one(p + uiPos, SA_SECTOR_SIZE - uiPos,
                   uiBase + (st_u32_t)uiPos, &tR);
        if (tR.bValid)
            iValid++;
    }
    return (float)iValid / 256.0f;
}

/*
 * feat_hw_immediate() - Score raw occurrences of a 2-byte HW address
 *                        immediate pattern, regardless of whether
 *                        they sit inside a valid instruction.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   iCount/20.0f capped at 1.0f, where iCount is the number of
 *   0xFF,0x8x-or-higher byte pairs found at any offset.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]24, code-analysis STEP)
 *   tested via uc24a_test_feat_code_analysis()
 */
static float feat_hw_immediate(const st_u8_t *p)
{
    int iCount = 0, i;
    /* -- [SAN]13. STEP: count 0xFF,0x8x+ pairs, saturate
     * at 20 -- */
    for (i = 0; i + 1 < (int)SA_SECTOR_SIZE; i++)
    {
        if (p[i] == 0xFFu && p[i + 1] >= 0x80u)
            iCount++;
    }
    return (iCount >= 20) ? 1.0f : (float)iCount / 20.0f;
}

/*
 * feat_hw_in_context() - Score HW address immediates found strictly
 *                         inside the extension words of a validly
 *                         decoded instruction (stricter than the raw
 *                         scan of feat_hw_immediate()).
 *
 * Parameters:
 *   p      [in] : 512-byte sector buffer.
 *   uiBase [in] : LBA-derived address of this sector.
 *
 * Returns:
 *   iHwCtx/4.0f capped at 1.0f (0.0f if no instruction decoded at
 *   all), where iHwCtx is the number of extension words matching the
 *   0xFF8x pattern across every validly decoded instruction.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]24, code-analysis STEP)
 *   tested via uc24a_test_feat_code_analysis()
 */
static float feat_hw_in_context(const st_u8_t *p, st_u32_t uiBase)
{
    disasm_result_t tR;
    int             iHwCtx = 0;
    int             iInstrs = 0;
    size_t          uiPos  = 0u;

    /* -- [SAN]14. STEP: forward-decode loop scoring HW
     * immediates found in-context -- */
    while (uiPos + 2u <= SA_SECTOR_SIZE)
    {
        size_t uiILen;
        int    iW;

        disasm_one(p + uiPos, SA_SECTOR_SIZE - uiPos,
                   uiBase + (st_u32_t)uiPos, &tR);

        if (!tR.bValid || tR.iWordCount <= 0)
            break;

        iInstrs++;
        uiILen = (size_t)tR.iWordCount * 2u;

        /* -- [SAN]15. STEP: scan up to 4 ext words for
         * 0xFF8x HW immediate -- */
        for (iW = 1; iW < tR.iWordCount && iW < 5; iW++)
        {
            st_u32_t uiExt = (st_u32_t)tR.auWords[iW];
            /* 16-bit extension containing 0xFF8x (high-byte = 0xFF,
             * low-byte >= 0x80) indicates a short HW address */
            if ((uiExt >> 8u) == 0xFFu && (uiExt & 0xFFu) >= 0x80u)
                iHwCtx++;
        }
        uiPos += uiILen;
    }

    if (iInstrs == 0) return 0.0f;
    return (iHwCtx >= 4) ? 1.0f : (float)iHwCtx / 4.0f;
}

/*
 * feat_timing_loops() - Score raw occurrences of the DBcc Dn timing-
 *                        loop opcode pattern.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   iCount/4.0f capped at 1.0f, where iCount is the number of
 *   0x51,0xC8-0xCF byte pairs (DBF D0..D7) found at any even offset.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]24, code-analysis STEP)
 *   tested via uc24a_test_feat_code_analysis()
 */
static float feat_timing_loops(const st_u8_t *p)
{
    int iCount = 0;
    size_t i;
    /* -- [SAN]16. STEP: count DBcc Dn (0x51C8-CF),
     * saturate at 4 -- */
    for (i = 0u; i + 1u < SA_SECTOR_SIZE; i += 2u)
    {
        /* DBcc Dn: opcode = 0x51C8..0x51CF (DBF D0..D7) */
        if (p[i] == 0x51u &&
            p[i + 1] >= 0xC8u && p[i + 1] <= 0xCFu)
            iCount++;
    }
    return (iCount >= 4) ? 1.0f : (float)iCount / 4.0f;
}

/*
 * feat_vbl_install() - Detect the "install a VBL handler" opcode
 *                       pattern.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   1.0f iff the byte pattern 21 FC ?? ?? ?? ?? 00 70 (MOVE.L
 *   #handler,$70.W) appears at any offset, 0.0f otherwise.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]24, code-analysis STEP)
 *   tested via uc24a_test_feat_code_analysis()
 */
static float feat_vbl_install(const st_u8_t *p)
{
    int i;
    /* MOVE.L #imm,$70.W = 21 FC ?? ?? ?? ?? 00 70 */
    /* -- [SAN]17. STEP: scan for MOVE.L #imm,$70.W
     * VBL-install pattern -- */
    for (i = 0; i + 7 < (int)SA_SECTOR_SIZE; i++)
    {
        if (p[i]     == 0x21u && p[i + 1] == 0xFCu &&
            p[i + 6] == 0x00u && p[i + 7] == 0x70u)
            return 1.0f;
    }
    return 0.0f;
}

/*
 * feat_sinus_profile() - Score how smoothly consecutive bytes vary,
 *                         characteristic of a sinusoid/lookup table.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   Ratio [0.0, 1.0] of consecutive-byte first-differences whose
 *   absolute value is <= 10.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]25, demo-specific STEP)
 *   tested via uc24a_test_feat_demo_specific()
 */
static float feat_sinus_profile(const st_u8_t *p)
{
    int    iSmall = 0;
    int    iPrev  = (int)p[0];
    size_t i;

    /* -- [SAN]18. STEP: ratio of consecutive-byte diffs
     * <= 10 (sinus profile) -- */
    for (i = 1u; i < SA_SECTOR_SIZE; i++)
    {
        int iDiff = (int)p[i] - iPrev;
        if (iDiff < 0) iDiff = -iDiff;
        if (iDiff <= 10) iSmall++;
        iPrev = (int)p[i];
    }
    return (float)iSmall / (float)(SA_SECTOR_SIZE - 1u);
}

/*
 * feat_graphics_pattern() - Score how many 16-bit words look like
 *                            valid ST palette entries.
 *
 * Parameters:
 *   p [in] : 512-byte sector buffer.
 *
 * Returns:
 *   Ratio [0.0, 1.0] of the 256 16-bit big-endian words whose F888
 *   bitmask is zero (each of R/G/B in 0-7, top nibble 0).
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]25, demo-specific STEP)
 *   tested via uc24a_test_feat_demo_specific()
 */
static float feat_graphics_pattern(const st_u8_t *p)
{
    int    iCount = 0;
    size_t i;

    /* -- [SAN]19. STEP: count palette words with F888
     * bitmask == 0 -- */
    for (i = 0u; i + 1u < SA_SECTOR_SIZE; i += 2u)
    {
        st_u16_t uiW = ((st_u16_t)p[i] << 8u) | (st_u16_t)p[i + 1];
        /* ST palette: bits F888 must all be zero (R/G/B each 0-7) */
        if ((uiW & 0xF888u) == 0u)
            iCount++;
    }
    return (float)iCount / 256.0f;
}

/*
 * feat_hw_byte_pair() - Score raw occurrences of a 0xFF,hi1-or-hi2
 *                        HW register byte pair (shared by the YM2149/
 *                        Shifter/MFP-FDC access features).
 *
 * Parameters:
 *   p     [in] : 512-byte sector buffer.
 *   uiHi1 [in] : first accepted low byte.
 *   uiHi2 [in] : second accepted low byte.
 *
 * Returns:
 *   iCount/4.0f capped at 1.0f, where iCount is the number of
 *   0xFF,uiHi1 or 0xFF,uiHi2 byte pairs found at any offset.
 *
 * This helper is currently called by:
 * - sector_features_extract() ([SAN]25, demo-specific STEP) -
 *   fYmAccess/fVideoAccess/fFdcAccess, tested via
 *   uc24a_test_feat_code_analysis()/uc24a_test_feat_demo_specific()
 */
static float feat_hw_byte_pair(const st_u8_t *p,
                                st_u8_t uiHi1, st_u8_t uiHi2)
{
    int iCount = 0, i;
    /* -- [SAN]20. STEP: count 0xFF,hi1/hi2 pairs,
     * saturate at 4 -- */
    for (i = 0; i + 1 < (int)SA_SECTOR_SIZE; i++)
    {
        if (p[i] == 0xFFu &&
            (p[i + 1] == uiHi1 || p[i + 1] == uiHi2))
            iCount++;
    }
    return (iCount >= 4) ? 1.0f : (float)iCount / 4.0f;
}

/* ------------------------------------------------------------------
 * sector_features_extract()
 * ------------------------------------------------------------------ */

st_error_t sector_features_extract(const st_u8_t    *pSector,
                                    st_u32_t          uiBase,
                                    sector_features_t *ptFeat)
{
    size_t uiCovered;
    int    iInstrs   = 0;
    int    iBranches = 0;
    int    iRelBr    = 0;

    /* -- [SAN]21. GUARD: reject NULL pSector/ptFeat -- */
    if (pSector == NULL || ptFeat == NULL)
    {
        LOG_ERROR("NULL parameter: pSector=%p ptFeat=%p",
                  (void *)pSector, (void *)ptFeat);
        return ST_ERROR;
    }

    memset(ptFeat, 0, sizeof(*ptFeat));

    /* -- [SAN]22. STEP: structural features (BPB/WD1772/
     * FAT/directory) -- */
    ptFeat->fBpbValid       = feat_bpb_valid(pSector);
    ptFeat->fWd1772Bootable = feat_wd1772_bootable(pSector);
    ptFeat->fFatPattern     = feat_fat_pattern(pSector);
    ptFeat->fDirDensity     = feat_dir_density(pSector);

    /* -- [SAN]23. STEP: byte-distribution features
     * (entropy/zero/E5/FF/ASCII/repeat) -- */
    ptFeat->fEntropy    = feat_entropy(pSector);
    ptFeat->fZeroRuns   = feat_byte_ratio(pSector, 0x00u);
    ptFeat->fE5Runs     = feat_byte_ratio(pSector, 0xE5u);
    ptFeat->fFfRuns     = feat_byte_ratio(pSector, 0xFFu);
    ptFeat->fAsciiRatio = feat_ascii_ratio(pSector);
    ptFeat->fRepeating  = feat_repeating(pSector);

    /* -- [SAN]24. STEP: code-analysis features (opcode/
     * align/branch/HW/timing/VBL) -- */
    uiCovered = opcode_fwd_scan(pSector, uiBase,
                                 &iInstrs, &iBranches, &iRelBr);

    ptFeat->fOpcodeDensity  = (float)uiCovered / (float)SA_SECTOR_SIZE;
    ptFeat->fWordAlignRatio = feat_word_align_ratio(pSector, uiBase);

    ptFeat->fBranchDensity = (iInstrs > 0)
        ? (float)iBranches / (float)iInstrs : 0.0f;
    ptFeat->fRelBranchValid = (iBranches > 0)
        ? (float)iRelBr / (float)iBranches : 0.0f;

    ptFeat->fHwImmediate = feat_hw_immediate(pSector);
    ptFeat->fHwInContext = feat_hw_in_context(pSector, uiBase);
    ptFeat->fTimingLoops = feat_timing_loops(pSector);
    ptFeat->fVblInstall  = feat_vbl_install(pSector);

    /* -- [SAN]25. STEP: demo-specific features (sinus/
     * graphics/YM/video/FDC) -- */
    ptFeat->fSinusProfile    = feat_sinus_profile(pSector);
    ptFeat->fGraphicsPattern = feat_graphics_pattern(pSector);
    ptFeat->fYmAccess        = feat_hw_byte_pair(pSector, 0x88u, 0x89u);
    ptFeat->fVideoAccess     = feat_hw_byte_pair(pSector, 0x82u, 0x83u);
    ptFeat->fFdcAccess       = feat_hw_byte_pair(pSector, 0xFAu, 0xFCu);

    /* -- [SAN]26. STEP: packer score = entropy if high
     * entropy + low opcode density -- */
    ptFeat->fPackerEntropy =
        (ptFeat->fEntropy > 0.87f && ptFeat->fOpcodeDensity < 0.10f)
        ? ptFeat->fEntropy : 0.0f;

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Cosine similarity (weighted)
 * ------------------------------------------------------------------ */

/*
 * cosine_similarity() - Weighted cosine similarity between two
 *                        24-dimensional feature vectors.
 *
 * Parameters:
 *   aA [in] : first feature vector (SA_FEATURE_DIM floats).
 *   aB [in] : second feature vector (SA_FEATURE_DIM floats).
 *
 * Returns:
 *   Cosine similarity in [0.0, 1.0] after per-dimension weighting by
 *   g_weights[]; 0.0f if either vector's weighted norm is near zero.
 *
 * This helper is currently called by:
 * - sector_classify() ([SAN]68, cosine STEP)
 *   tested via uc24a_test_db_learn_classify()
 */
static float cosine_similarity(const float *aA, const float *aB)
{
    float fDot = 0.0f;
    float fNa  = 0.0f;
    float fNb  = 0.0f;
    int   i;

    /* -- [SAN]27. STEP: weighted dot product + norms
     * accumulation loop -- */
    for (i = 0; i < SA_FEATURE_DIM; i++)
    {
        float fWa = aA[i] * g_weights[i];
        float fWb = aB[i] * g_weights[i];
        fDot += fWa * fWb;
        fNa  += fWa * fWa;
        fNb  += fWb * fWb;
    }
    /* -- [SAN]28. GUARD: near-zero norm scores 0 instead
     * of dividing by ~0 -- */
    if (fNa < 1e-9f || fNb < 1e-9f) return 0.0f;
    return fDot / (sqrtf(fNa) * sqrtf(fNb));
}

/*
 * feat_as_array() - Reinterpret a feature struct as a plain float
 *                    array (same memory layout, see REQ-SAN-010).
 *
 * Parameters:
 *   ptF [in] : feature vector.
 *
 * Returns:
 *   ptF cast to (const float *), SA_FEATURE_DIM elements long.
 *
 * This helper is currently called by:
 * - sector_db_learn() ([SAN]41)
 * - sector_classify() ([SAN]68)
 *   (deliberately carries no dedicated tag of its own - R24 §2
 *   exemption: single-expression, no branch, no side effect)
 */
static const float *feat_as_array(const sector_features_t *ptF)
{
    return (const float *)ptF;  /* struct is a flat array of floats */
}

/* ------------------------------------------------------------------
 * Database management
 * ------------------------------------------------------------------ */

st_error_t sector_db_create(sector_db_t **pptDb)
{
    sector_db_t *ptDb;

    /* -- [SAN]29. GUARD: reject NULL pptDb -- */
    if (pptDb == NULL)
    {
        LOG_ERROR("NULL parameter: pptDb=%p", (void *)pptDb);
        return ST_ERROR;
    }

    ptDb = (sector_db_t *)malloc(sizeof(sector_db_t));
    /* -- [SAN]30. GUARD: malloc failure -- */
    if (ptDb == NULL)
    {
        LOG_ERROR("malloc failed for sector_db_t");
        return ST_ERROR;
    }

    /* -- [SAN]31. STEP: zero-init and hand ownership to
     * caller -- */
    memset(ptDb, 0, sizeof(*ptDb));
    *pptDb = ptDb;
    LOG_TRACE("ptDb=%p", (void *)ptDb);
    return ST_NO_ERROR;
}

st_error_t sector_db_destroy(sector_db_t **pptDb)
{
    /* -- [SAN]32. GUARD: reject NULL pptDb -- */
    if (pptDb == NULL)
    {
        LOG_ERROR("NULL parameter: pptDb=%p", (void *)pptDb);
        return ST_ERROR;
    }
    /* -- [SAN]33. STEP: free and NULL the handle
     * (idempotent) -- */
    if (*pptDb != NULL)
    {
        free(*pptDb);
        *pptDb = NULL;
    }
    return ST_NO_ERROR;
}

/*
 * db_slot() - Find the existing centroid slot for eType, or allocate
 *             a new one.
 *
 * Parameters:
 *   ptDb    [in] : target database.
 *   eType   [in] : sector type to find/allocate a slot for.
 *   szLabel [in] : label for a newly allocated slot (may be NULL,
 *                  in which case sector_type_name(eType) is used).
 *
 * Returns:
 *   Pointer to the (existing or newly zero-initialized) slot, or
 *   NULL if the database is already at SA_DB_MAX_TYPES capacity.
 *
 * This helper is currently called by:
 * - sector_db_learn() ([SAN]40, STEP)
 *   tested via uc24a_test_db_lifecycle()/uc24a_test_db_learn_classify()
 */
static sector_centroid_t *db_slot(sector_db_t  *ptDb,
                                   sector_type_t eType,
                                   const char   *szLabel)
{
    int i;

    /* -- [SAN]34. STEP: reuse an existing slot for eType if
     * one was already allocated -- */
    for (i = 0; i < ptDb->iTypeCount; i++)
        if (ptDb->atTypes[i].eType == eType)
            return &ptDb->atTypes[i];

    /* -- [SAN]35. GUARD: database full (SA_DB_MAX_TYPES
     * slots already used) -- */
    if (ptDb->iTypeCount >= SA_DB_MAX_TYPES)
        return NULL;

    /* -- [SAN]36. STEP: allocate and label a new slot -- */
    {
        sector_centroid_t *pt = &ptDb->atTypes[ptDb->iTypeCount++];
        memset(pt, 0, sizeof(*pt));
        pt->eType = eType;
        if (szLabel != NULL)
            strncpy(pt->szLabel, szLabel, sizeof(pt->szLabel) - 1u);
        else
            strncpy(pt->szLabel,
                    sector_type_name(eType), sizeof(pt->szLabel) - 1u);
        return pt;
    }
}

st_error_t sector_db_learn(sector_db_t       *ptDb,
                            const st_u8_t     *pSector,
                            st_u32_t           uiBase,
                            sector_type_t      eType,
                            const char        *szLabel)
{
    sector_features_t tFeat;
    sector_centroid_t *pt;
    const float       *aF;
    int                i;

    /* -- [SAN]37. GUARD: reject NULL ptDb/pSector -- */
    if (ptDb == NULL || pSector == NULL)
    {
        LOG_ERROR("NULL parameter: ptDb=%p pSector=%p",
                  (void *)ptDb, (void *)pSector);
        return ST_ERROR;
    }
    /* -- [SAN]38. GUARD: eType must be a real, non-UNKNOWN
     * enum value -- */
    if ((int)eType <= 0 || eType >= SECTOR_TYPE_COUNT)
    {
        LOG_ERROR("invalid eType=%d", (int)eType);
        return ST_ERROR;
    }

    /* -- [SAN]39. STEP: propagate a feature-extraction
     * failure -- */
    if (sector_features_extract(pSector, uiBase, &tFeat) != ST_NO_ERROR)
        return ST_ERROR;

    /* -- [SAN]40. STEP: propagate a full-database failure
     * from db_slot() -- */
    pt = db_slot(ptDb, eType, szLabel);
    if (pt == NULL)
    {
        LOG_ERROR("DB full (iTypeCount=%d)", ptDb->iTypeCount);
        return ST_ERROR;
    }

    /* -- [SAN]41. STEP: accumulate sample's vector into
     * slot's sum -- */
    aF = feat_as_array(&tFeat);
    for (i = 0; i < SA_FEATURE_DIM; i++)
        pt->afAccum[i] += aF[i];
    pt->iSamples++;

    return ST_NO_ERROR;
}

st_error_t sector_db_finalize(sector_db_t *ptDb)
{
    int i, j;

    /* -- [SAN]42. GUARD: reject NULL ptDb -- */
    if (ptDb == NULL)
    {
        LOG_ERROR("NULL parameter: ptDb=%p", (void *)ptDb);
        return ST_ERROR;
    }

    for (i = 0; i < ptDb->iTypeCount; i++)
    {
        sector_centroid_t *pt = &ptDb->atTypes[i];
        /* -- [SAN]43. STEP: skip a slot with zero learned
         * samples -- */
        if (pt->iSamples == 0) continue;
        /* -- [SAN]44. STEP: centroid = accumulator /
         * sample count -- */
        for (j = 0; j < SA_FEATURE_DIM; j++)
            pt->afFeatures[j] = pt->afAccum[j] / (float)pt->iSamples;
    }
    return ST_NO_ERROR;
}

st_error_t sector_db_bootstrap_defaults(sector_db_t *ptDb)
{
    st_u8_t aSec[SA_SECTOR_SIZE];

    /* -- [SAN]45. GUARD: reject NULL ptDb -- */
    if (ptDb == NULL)
    {
        LOG_ERROR("NULL parameter: ptDb=%p", (void *)ptDb);
        return ST_ERROR;
    }

    /* -- [SAN]46. STEP: seed 6 trivial types from
     * hand-built sectors -- */
    /* BSS / zero-filled */
    memset(aSec, 0x00, sizeof(aSec));
    sector_db_learn(ptDb, aSec, 0u, SECTOR_BSS_ZERO, "bss_zero");

    /* Unformatted (erased sector) */
    memset(aSec, 0xFF, sizeof(aSec));
    sector_db_learn(ptDb, aSec, 0u, SECTOR_UNFORMATTED, "unformatted");

    /* FAT12 header pattern (media byte + EOC chain) */
    memset(aSec, 0x00, sizeof(aSec));
    aSec[0] = 0xF9u; aSec[1] = 0xFFu; aSec[2] = 0xFFu;
    aSec[3] = 0xFFu; aSec[4] = 0xFFu;
    sector_db_learn(ptDb, aSec, 0u, SECTOR_FAT12, "fat12");

    /* Directory: 16 end-of-directory entries (all zeros) */
    memset(aSec, 0x00, sizeof(aSec));
    sector_db_learn(ptDb, aSec, 0u, SECTOR_DIRECTORY, "directory");

    /* Deleted directory: all 0xE5 */
    memset(aSec, 0xE5u, sizeof(aSec));
    sector_db_learn(ptDb, aSec, 0u, SECTOR_DIRECTORY_DELETED,
                    "directory_deleted");

    /* Data / binary: mid-range entropy, no special pattern */
    {
        int i;
        for (i = 0; i < (int)SA_SECTOR_SIZE; i++)
            aSec[i] = (st_u8_t)(i & 0xFFu);
    }
    sector_db_learn(ptDb, aSec, 0u, SECTOR_DATA_BINARY, "data_binary");

    /* -- [SAN]47. RESULT: finalize the 6 seeded
     * centroids -- */
    return sector_db_finalize(ptDb);
}

/* ------------------------------------------------------------------
 * Persistence
 * ------------------------------------------------------------------ */

/*
 * Binary layout of sector_db.bin:
 *   4  bytes : magic SA_DB_MAGIC
 *   4  bytes : iTypeCount  (int, little-endian)
 *   4  bytes : iSigCount   (int, little-endian)
 *   Per type (iTypeCount):
 *     4  bytes : eType
 *    32  bytes : szLabel
 *     24×4 bytes : afFeatures (float LE)
 *     4  bytes : iSamples
 *   Per sig (iSigCount):
 *    48  bytes : szName
 *     4  bytes : eType
 *     4  bytes : iOffset
 *    16  bytes : aPattern
 *    16  bytes : aMask
 *     4  bytes : iPatternLen
 */

st_error_t sector_db_save(const sector_db_t *ptDb, const char *szPath)
{
    FILE   *pF;
    int     i, j;
    st_u32_t uiMagic = SA_DB_MAGIC;

    /* -- [SAN]48. GUARD: reject NULL ptDb/szPath -- */
    if (ptDb == NULL || szPath == NULL)
    {
        LOG_ERROR("NULL parameter: ptDb=%p szPath=%p",
                  (void *)ptDb, (void *)szPath);
        return ST_ERROR;
    }

    pF = fopen(szPath, "wb");
    /* -- [SAN]49. GUARD: fopen() failure (unwritable path) -- */
    if (pF == NULL)
    {
        LOG_ERROR("fopen failed: %s", szPath);
        return ST_ERROR;
    }

    /* -- [SAN]50. STEP: write magic + type/sig counts -- */
    fwrite(&uiMagic,          sizeof(uiMagic),       1u, pF);
    fwrite(&ptDb->iTypeCount, sizeof(int),            1u, pF);
    fwrite(&ptDb->iSigCount,  sizeof(int),            1u, pF);

    /* -- [SAN]51. STEP: write each centroid (type, label,
     * 24 floats, sample count) -- */
    for (i = 0; i < ptDb->iTypeCount; i++)
    {
        const sector_centroid_t *pt = &ptDb->atTypes[i];
        int eT = (int)pt->eType;
        fwrite(&eT,            sizeof(int),           1u, pF);
        fwrite(pt->szLabel,    sizeof(pt->szLabel),   1u, pF);
        for (j = 0; j < SA_FEATURE_DIM; j++)
            fwrite(&pt->afFeatures[j], sizeof(float), 1u, pF);
        fwrite(&pt->iSamples,  sizeof(int),           1u, pF);
    }

    /* -- [SAN]52. STEP: write each packer signature
     * (name/type/offset/pattern/mask) -- */
    for (i = 0; i < ptDb->iSigCount; i++)
    {
        const sector_packer_sig_t *ps = &ptDb->atSigs[i];
        int eT = (int)ps->eType;
        fwrite(ps->szName,      sizeof(ps->szName),   1u, pF);
        fwrite(&eT,             sizeof(int),          1u, pF);
        fwrite(&ps->iOffset,    sizeof(int),          1u, pF);
        fwrite(ps->aPattern,    sizeof(ps->aPattern), 1u, pF);
        fwrite(ps->aMask,       sizeof(ps->aMask),    1u, pF);
        fwrite(&ps->iPatternLen,sizeof(int),          1u, pF);
    }

    /* -- [SAN]53. RESULT: close file, log summary -- */
    fclose(pF);
    LOG_INFO("saved %d types %d sigs to %s",
             ptDb->iTypeCount, ptDb->iSigCount, szPath);
    return ST_NO_ERROR;
}

st_error_t sector_db_load(sector_db_t *ptDb, const char *szPath)
{
    FILE    *pF;
    st_u32_t uiMagic = 0u;
    int      iTypes  = 0;
    int      iSigs   = 0;
    int      i, j;

    /* -- [SAN]54. GUARD: reject NULL ptDb/szPath -- */
    if (ptDb == NULL || szPath == NULL)
    {
        LOG_ERROR("NULL parameter: ptDb=%p szPath=%p",
                  (void *)ptDb, (void *)szPath);
        return ST_ERROR;
    }

    pF = fopen(szPath, "rb");
    /* -- [SAN]55. STEP: missing file is silent ST_ERROR,
     * not logged -- */
    if (pF == NULL)
        return ST_ERROR;   /* file absent — not an error for the caller */

    /* -- [SAN]56. GUARD: bad/missing magic number -- */
    if (fread(&uiMagic, sizeof(uiMagic), 1u, pF) != 1u ||
        uiMagic != SA_DB_MAGIC)
    {
        LOG_ERROR("bad magic in %s: 0x%08X", szPath, uiMagic);
        fclose(pF);
        return ST_ERROR;
    }

    /* -- [SAN]57. GUARD: corrupt header - short read or
     * counts out of bounds -- */
    if (fread(&iTypes, sizeof(int), 1u, pF) != 1u ||
        fread(&iSigs,  sizeof(int), 1u, pF) != 1u ||
        iTypes < 0 || iTypes > SA_DB_MAX_TYPES ||
        iSigs  < 0 || iSigs  > SA_SIG_MAX_SIGS)
    {
        LOG_ERROR("corrupt header in %s", szPath);
        fclose(pF);
        return ST_ERROR;
    }

    /* -- [SAN]58. STEP: reset and read iTypes
     * centroids -- */
    memset(ptDb->atTypes, 0, sizeof(ptDb->atTypes));
    ptDb->iTypeCount = 0;

    for (i = 0; i < iTypes; i++)
    {
        sector_centroid_t *pt = &ptDb->atTypes[i];
        int eT = 0;
        fread(&eT,           sizeof(int),          1u, pF);
        fread(pt->szLabel,   sizeof(pt->szLabel),  1u, pF);
        for (j = 0; j < SA_FEATURE_DIM; j++)
            fread(&pt->afFeatures[j], sizeof(float), 1u, pF);
        fread(&pt->iSamples, sizeof(int),          1u, pF);
        pt->eType = (sector_type_t)eT;
    }
    ptDb->iTypeCount = iTypes;

    /* -- [SAN]59. STEP: reset and read iSigs packer
     * signatures -- */
    memset(ptDb->atSigs, 0, sizeof(ptDb->atSigs));
    ptDb->iSigCount = 0;

    for (i = 0; i < iSigs; i++)
    {
        sector_packer_sig_t *ps = &ptDb->atSigs[i];
        int eT = 0;
        fread(ps->szName,      sizeof(ps->szName),   1u, pF);
        fread(&eT,             sizeof(int),          1u, pF);
        fread(&ps->iOffset,    sizeof(int),          1u, pF);
        fread(ps->aPattern,    sizeof(ps->aPattern), 1u, pF);
        fread(ps->aMask,       sizeof(ps->aMask),    1u, pF);
        fread(&ps->iPatternLen,sizeof(int),          1u, pF);
        ps->eType = (sector_type_t)eT;
    }
    ptDb->iSigCount = iSigs;

    /* -- [SAN]60. RESULT: close file, log summary -- */
    fclose(pF);
    LOG_INFO("loaded %d types %d sigs from %s", iTypes, iSigs, szPath);
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Packer signature matching
 * ------------------------------------------------------------------ */

/*
 * packer_scan() - Scan the database's packer signatures for a match
 *                  against the raw sector bytes.
 *
 * Parameters:
 *   ptDb    [in]  : database holding the signatures to check.
 *   pSector [in]  : raw 512-byte sector buffer.
 *   peType  [out] : set to the matching signature's type if found
 *                    (untouched otherwise).
 *
 * Returns:
 *   The matching signature's name, or NULL if none matched.
 *
 * This helper is currently called by:
 * - sector_classify() ([SAN]67, STEP)
 *   tested via uc24a_test_packer_signature()
 */
static const char *packer_scan(const sector_db_t *ptDb,
                                const st_u8_t     *pSector,
                                sector_type_t     *peType)
{
    int i, j;

    /* -- [SAN]61. STEP: iterate sigs, skip malformed
     * pattern length -- */
    for (i = 0; i < ptDb->iSigCount; i++)
    {
        const sector_packer_sig_t *ps = &ptDb->atSigs[i];
        int iStart, iEnd;

        if (ps->iPatternLen <= 0 ||
            ps->iPatternLen > SA_SIG_MAX_LEN)
            continue;

        /* -- [SAN]62. DISPATCH BRANCH: fixed offset vs
         * search-anywhere scan range -- */
        if (ps->iOffset >= 0)
        {
            iStart = ps->iOffset;
            iEnd   = ps->iOffset + 1;
        }
        else
        {
            iStart = 0;
            iEnd   = (int)SA_SECTOR_SIZE - ps->iPatternLen;
        }

        for (j = iStart; j < iEnd; j++)
        {
            int    k;
            int    bMatch = 1;

            if (j + ps->iPatternLen > (int)SA_SECTOR_SIZE)
                break;

            /* -- [SAN]63. STEP: masked byte-pattern match
             * at this candidate offset -- */
            for (k = 0; k < ps->iPatternLen && bMatch; k++)
            {
                if ((pSector[j + k] & ps->aMask[k]) !=
                    (ps->aPattern[k] & ps->aMask[k]))
                    bMatch = 0;
            }

            /* -- [SAN]64. RESULT: first match wins,
             * returns immediately -- */
            if (bMatch)
            {
                *peType = ps->eType;
                return ps->szName;
            }
        }
    }
    return NULL;
}

/* ------------------------------------------------------------------
 * sector_classify()
 * ------------------------------------------------------------------ */

st_error_t sector_classify(const sector_db_t       *ptDb,
                             const sector_features_t *ptFeat,
                             const st_u8_t           *pSector,
                             sector_match_t          *aMatches,
                             int                      iMaxMatches,
                             int                     *piCount)
{
    const float   *aF;
    sector_type_t  eSigType = SECTOR_UNKNOWN;
    const char    *szSigName;
    int            i, j;

    /* -- [SAN]65. GUARD: reject any NULL pointer parameter -- */
    if (ptDb == NULL || ptFeat == NULL || pSector == NULL ||
        aMatches == NULL || piCount == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }
    /* -- [SAN]66. GUARD: iMaxMatches must be >= 1 -- */
    if (iMaxMatches < 1)
    {
        LOG_ERROR("iMaxMatches=%d must be >= 1", iMaxMatches);
        return ST_ERROR;
    }

    *piCount = 0;

    /* -- [SAN]67. STEP: packer sig match short-circuits
     * with score=1.0 -- */
    szSigName = packer_scan(ptDb, pSector, &eSigType);
    if (szSigName != NULL)
    {
        aMatches[0].eType  = eSigType;
        aMatches[0].fScore = 1.0f;
        strncpy(aMatches[0].szLabel, szSigName,
                sizeof(aMatches[0].szLabel) - 1u);
        *piCount = 1;
        return ST_NO_ERROR;
    }

    /* -- [SAN]68. STEP: weighted cosine similarity vs
     * every centroid -- */
    aF = feat_as_array(ptFeat);

    /* -- [SAN]69. STEP: insertion-sort into aMatches by
     * descending score -- */
    for (i = 0; i < ptDb->iTypeCount; i++)
    {
        const sector_centroid_t *pt = &ptDb->atTypes[i];
        sector_match_t tM;
        int iPos;

        tM.eType  = pt->eType;
        tM.fScore = cosine_similarity(aF, pt->afFeatures);
        strncpy(tM.szLabel, pt->szLabel, sizeof(tM.szLabel) - 1u);

        /* Find insertion position */
        iPos = *piCount;
        while (iPos > 0 && aMatches[iPos - 1].fScore < tM.fScore)
            iPos--;

        if (iPos >= iMaxMatches)
            continue;

        /* Shift down */
        for (j = ST_MIN(*piCount, iMaxMatches - 1); j > iPos; j--)
            aMatches[j] = aMatches[j - 1];

        aMatches[iPos] = tM;
        if (*piCount < iMaxMatches)
            (*piCount)++;
    }

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * sector_type_name()
 * ------------------------------------------------------------------ */

const char *sector_type_name(sector_type_t eType)
{
    static const char *aszNames[SECTOR_TYPE_COUNT] =
    {
        "unknown",
        "bootsector_noboot",
        "bootsector_boot",
        "fat12",
        "directory",
        "directory_deleted",
        "code_demo",
        "code_gemdos",
        "code_packer",
        "data_sinus",
        "data_ascii",
        "data_binary",
        "data_packed",
        "bss_zero",
        "unformatted",
        "protection"
    };

    /* -- [SAN]70. GUARD: out-of-range enum returns
     * "unknown" -- */
    if (eType < 0 || (int)eType >= SECTOR_TYPE_COUNT)
        return "unknown";
    /* -- [SAN]71. RESULT: static string table lookup -- */
    return aszNames[(int)eType];
}
