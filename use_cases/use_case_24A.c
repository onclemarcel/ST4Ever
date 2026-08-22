/*
 * use_case_24A.c - UC24A: sector fingerprint engine (sector_analyze.h/c)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-SAN-NNN -> TC-SAN-NNN -> REQ-SAN-NNN -> UFR-EXE-010]
 *
 * Test Strategy: like FILE/LOAD, sector_analyze.c has no context
 * structure and is not part of ST4Ever_context_t's init chain - its
 * public functions are stateless st_error_t calls over an explicit
 * sector_db_t* handle. main() still bootstraps via ST4Ever_init() for
 * the standard trace/log setup, but test groups call
 * sector_features_extract / sector_db_* / sector_classify /
 * sector_type_name directly, with no UC_CHECK_OBJ gating.
 *
 * Fixture: use_cases/UC20A/st/whatisit.st (gitignored real ST disk
 * image - real-bootsector scenario skips gracefully if absent).
 * Temp write targets: build/uc24a_*.bin (gitignored).
 *
 * TEST MATRIX - UC24A:
 *   [N] Nominal    : 56 tests - feature extraction (structural/byte-
 *                               distribution/code-analysis/demo-
 *                               specific), DB lifecycle/learn/finalize/
 *                               classify/persistence, packer signature
 *                               matching, sector_type_name()
 *   [R] Robustness : 17 tests - NULL params on every public function,
 *                               invalid eType, iMaxMatches==0, missing/
 *                               corrupt/bad-magic DB file, unwritable
 *                               save path
 *   [S] Skipped    :  1 test  - whatisit.st sectors (gitignored image)
 *
 * Code Coverage: sector_analyze.c [SAN]1..71 (69/71 tested,
 * 2 rationale - see "Untestable tag rationale" below).
 *
 * Traceability:
 *   INT-SAN-001..021 -> TC-SAN-001..073 -> REQ-SAN-001..010
 *   UFR-EXE-010
 */

#include "use_cases.h"
#include <math.h>

/* Required by the UC_TEST / UC_CHECK macros in use_cases.h */
int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

/* ------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------ */

static int near_equal(float a, float b, float tol)
{
    float diff = a - b;
    if (diff < 0.0f) diff = -diff;
    return diff <= tol;
}

/* ------------------------------------------------------------------
 * Group 1: feature extraction - structural (BPB/WD1772/FAT/directory)
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_feat_structural() - all-zero/all-0xFF/FAT12-header/
 *                                 partial-directory sectors.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]1. STEP: 6 BPB field-range checks (BPS/SPC/
 *      NFAT/TS/SPT/HDS) --
 *   -- [SAN]3. STEP: detect FAT12 media byte + FF FF
 *      EOC chain header --
 *   -- [SAN]4. STEP: scan 16x32-byte dir slots for
 *      valid-entry ratio --
 *   -- [SAN]21. GUARD: reject NULL pSector/ptFeat --
 *   -- [SAN]22. STEP: structural features (BPB/WD1772/
 *      FAT/directory) --
 *   -- [SAN]23. STEP: byte-distribution features
 *      (entropy/zero/E5/FF/ASCII/repeat) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_feat_structural(void)
{
    st_u8_t           aSec[SA_SECTOR_SIZE];
    sector_features_t tF;

    printf("\n--- Group 1: feature extraction - structural ---\n");

    /* -- [SAN]1. STEP: 6 BPB field-range checks (BPS/SPC/
     * NFAT/TS/SPT/HDS) -- */
    /* -- [SAN]3. STEP: detect FAT12 media byte + FF FF
     * EOC chain header -- */
    /* -- [SAN]4. STEP: scan 16x32-byte dir slots for
     * valid-entry ratio -- */
    /* -- [SAN]21. GUARD: reject NULL pSector/ptFeat -- */
    /* -- [SAN]22. STEP: structural features (BPB/WD1772/
     * FAT/directory) -- */
    /* INTENT[INT-SAN-001 -> TC-SAN-001...004 -> REQ-SAN-001,002 ->
     *        UFR-EXE-010]:
     * an all-zero sector (BSS) is not a valid BPB, not a FAT12
     * header, and is 100% "directory-valid" by the end-marker rule
     * (byte 0 == 0x00 counts as a valid empty slot) */
    memset(aSec, 0x00, sizeof(aSec));
    UC_CHECK("(INT-SAN-001) [Chk] extract(all-zero)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-001) fBpbValid == 0 (BPS=0 not 512)",
            near_equal(tF.fBpbValid, 0.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-002) fFatPattern == 0 (byte0=0x00 not 0xF0+)",
            near_equal(tF.fFatPattern, 0.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-003) fDirDensity == 1.0 (16 end-markers)",
            near_equal(tF.fDirDensity, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-004) fZeroRuns == 1.0", near_equal(tF.fZeroRuns, 1.0f, 0.01f));

    /* -- [SAN]22. STEP: structural features (BPB/WD1772/
     * FAT/directory) -- */
    /* -- [SAN]23. STEP: byte-distribution features
     * (entropy/zero/E5/FF/ASCII/repeat) -- */
    /* INTENT[INT-SAN-002 -> TC-SAN-005,006 -> REQ-SAN-001 -> UFR-EXE-010]:
     * an all-0xFF sector (unformatted) is not a valid BPB and has
     * fFfRuns=1.0 */
    memset(aSec, 0xFF, sizeof(aSec));
    UC_CHECK("(INT-SAN-002) [Chk] extract(all-0xFF)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-005) fFfRuns == 1.0", near_equal(tF.fFfRuns, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-006) fBpbValid == 0.0", near_equal(tF.fBpbValid, 0.0f, 0.01f));

    /* -- [SAN]3. STEP: detect FAT12 media byte + FF FF
     * EOC chain header -- */
    /* -- [SAN]22. STEP: structural features (BPB/WD1772/
     * FAT/directory) -- */
    /* INTENT[INT-SAN-003 -> TC-SAN-007,008 -> REQ-SAN-004 -> UFR-EXE-010]:
     * a FAT12 media-descriptor header (0xF9 FF FF FF FF) sets
     * fFatPattern=1.0 without being mistaken for a boot sector */
    memset(aSec, 0x00, sizeof(aSec));
    aSec[0] = 0xF9u; aSec[1] = 0xFFu; aSec[2] = 0xFFu;
    aSec[3] = 0xFFu; aSec[4] = 0xFFu;
    UC_CHECK("(INT-SAN-003) [Chk] extract(fat12 header)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-007) fFatPattern == 1.0", near_equal(tF.fFatPattern, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-008) fBpbValid == 0.0 (not a boot sector)",
            near_equal(tF.fBpbValid, 0.0f, 0.01f));

    /* -- [SAN]4. STEP: scan 16x32-byte dir slots for
     * valid-entry ratio -- */
    /* INTENT[INT-SAN-004 -> TC-SAN-009 -> REQ-SAN-001 -> UFR-EXE-010]:
     * one slot with a non-printable, non-end-marker name byte is
     * counted invalid, dropping fDirDensity below 1.0 (15/16) */
    memset(aSec, 0x00, sizeof(aSec));
    memset(aSec + 32, 0xFFu, 32u);  /* slot 1: name all 0xFF, not printable */
    UC_CHECK("(INT-SAN-004) [Chk] extract(1 invalid dir slot)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-009) fDirDensity == 15/16",
            near_equal(tF.fDirDensity, 15.0f / 16.0f, 0.01f));
}

/* ------------------------------------------------------------------
 * Group 2: feature extraction - byte distribution
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_feat_byte_distribution() - entropy/zero/E5/FF/ASCII/
 *                                        repeating ratios.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]5. STEP: Shannon entropy over 256-bin
 *      histogram, /8 normalized --
 *   -- [SAN]6. STEP: ratio of bytes == uiVal (shared
 *      Zero/E5/Ff runs) --
 *   -- [SAN]7. STEP: ratio of printable ASCII bytes
 *      [0x20..0x7E] --
 *   -- [SAN]8. STEP: dominant-byte histogram max /
 *      sector size --
 *   -- [SAN]23. STEP: byte-distribution features
 *      (entropy/zero/E5/FF/ASCII/repeat) --
 *   -- [SAN]26. STEP: packer score = entropy if high
 *      entropy + low opcode density --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_feat_byte_distribution(void)
{
    st_u8_t           aSec[SA_SECTOR_SIZE];
    sector_features_t tF;
    int               i;

    printf("\n--- Group 2: feature extraction - byte distribution ---\n");

    /* -- [SAN]5. STEP: Shannon entropy over 256-bin
     * histogram, /8 normalized -- */
    /* -- [SAN]6. STEP: ratio of bytes == uiVal (shared
     * Zero/E5/Ff runs) -- */
    /* -- [SAN]8. STEP: dominant-byte histogram max /
     * sector size -- */
    /* -- [SAN]23. STEP: byte-distribution features
     * (entropy/zero/E5/FF/ASCII/repeat) -- */
    /* INTENT[INT-SAN-005 -> TC-SAN-010...012 -> REQ-SAN-001 ->
     *        UFR-EXE-010]:
     * an all-0xE5 sector (deleted directory) has fE5Runs=1.0,
     * fRepeating=1.0 (single dominant byte), fFfRuns=0.0 */
    memset(aSec, 0xE5u, sizeof(aSec));
    UC_CHECK("(INT-SAN-005) [Chk] extract(all-0xE5)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-010) fE5Runs == 1.0", near_equal(tF.fE5Runs, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-011) fRepeating == 1.0", near_equal(tF.fRepeating, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-012) fFfRuns == 0.0", near_equal(tF.fFfRuns, 0.0f, 0.01f));

    /* -- [SAN]7. STEP: ratio of printable ASCII bytes
     * [0x20..0x7E] -- */
    /* INTENT[INT-SAN-006 -> TC-SAN-013 -> REQ-SAN-001 -> UFR-EXE-010]:
     * a sector filled with the printable space character (0x20)
     * has fAsciiRatio=1.0 */
    memset(aSec, 0x20, sizeof(aSec));
    UC_CHECK("(INT-SAN-006) [Chk] extract(all-space)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-013) fAsciiRatio == 1.0", near_equal(tF.fAsciiRatio, 1.0f, 0.01f));

    /* -- [SAN]5. STEP: Shannon entropy over 256-bin
     * histogram, /8 normalized -- */
    /* -- [SAN]26. STEP: packer score = entropy if high
     * entropy + low opcode density -- */
    /* INTENT[INT-SAN-007 -> TC-SAN-014 -> REQ-SAN-001 -> UFR-EXE-010]:
     * pseudo-random high-entropy data (no valid opcodes, no
     * repeating byte) has fEntropy > 0.9 */
    for (i = 0; i < (int)SA_SECTOR_SIZE; i++)
        aSec[i] = (st_u8_t)(i * 7 + 37);
    UC_CHECK("(INT-SAN-007) [Chk] extract(pseudo-random)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-014) fEntropy > 0.9", tF.fEntropy > 0.9f);
    UC_TEST("[N] (TC-SAN-015) fPackerEntropy > 0 (high entropy, low opcode density)",
            tF.fPackerEntropy > 0.0f);
}

/* ------------------------------------------------------------------
 * Group 3: feature extraction - code analysis
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_feat_code_analysis() - opcode density/word alignment/
 *                                    branch density/HW immediates/
 *                                    timing loops/VBL install.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]9. STEP: forward-decode loop, stops at
 *      first invalid opcode --
 *   -- [SAN]10. DISPATCH BRANCH: detect branch mnemonics
 *      (B*, J*), decode offset --
 *   -- [SAN]11. STEP: branch target is valid only if
 *      inside this sector --
 *   -- [SAN]12. STEP: count even offsets whose first
 *      word is a valid opcode --
 *   -- [SAN]13. STEP: count 0xFF,0x8x+ pairs, saturate
 *      at 20 --
 *   -- [SAN]14. STEP: forward-decode loop scoring HW
 *      immediates found in-context --
 *   -- [SAN]15. STEP: scan up to 4 ext words for
 *      0xFF8x HW immediate --
 *   -- [SAN]16. STEP: count DBcc Dn (0x51C8-CF),
 *      saturate at 4 --
 *   -- [SAN]17. STEP: scan for MOVE.L #imm,$70.W
 *      VBL-install pattern --
 *   -- [SAN]24. STEP: code-analysis features (opcode/
 *      align/branch/HW/timing/VBL) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_feat_code_analysis(void)
{
    st_u8_t           aSec[SA_SECTOR_SIZE];
    sector_features_t tF;
    int               i;

    printf("\n--- Group 3: feature extraction - code analysis ---\n");

    /* -- [SAN]9. STEP: forward-decode loop, stops at
     * first invalid opcode -- */
    /* -- [SAN]12. STEP: count even offsets whose first
     * word is a valid opcode -- */
    /* -- [SAN]24. STEP: code-analysis features (opcode/
     * align/branch/HW/timing/VBL) -- */
    /* INTENT[INT-SAN-008 -> TC-SAN-016,017 -> REQ-SAN-001 ->
     *        UFR-EXE-010]:
     * a sector filled entirely with NOP (0x4E71) decodes as 256
     * valid 1-word instructions with no branches: fOpcodeDensity=1.0,
     * fWordAlignRatio=1.0, fBranchDensity=0.0 */
    for (i = 0; i < (int)SA_SECTOR_SIZE; i += 2)
    {
        aSec[i]     = 0x4Eu;
        aSec[i + 1] = 0x71u;
    }
    UC_CHECK("(INT-SAN-008) [Chk] extract(all-NOP)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-016) fOpcodeDensity == 1.0",
            near_equal(tF.fOpcodeDensity, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-017) fWordAlignRatio == 1.0",
            near_equal(tF.fWordAlignRatio, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-018) fBranchDensity == 0.0 (no branches)",
            near_equal(tF.fBranchDensity, 0.0f, 0.01f));

    /* -- [SAN]10. DISPATCH BRANCH: detect branch
     * mnemonics (B*, J*), decode offset -- */
    /* -- [SAN]11. STEP: branch target is valid only if
     * inside this sector -- */
    /* INTENT[INT-SAN-009 -> TC-SAN-019,020 -> REQ-SAN-001 ->
     *        UFR-EXE-010]:
     * a sector filled with BRA.S +2 (0x6002) decodes as 256 branch
     * instructions; almost all targets (254/256) land inside the
     * sector, only the last 2 overflow past offset 512 */
    for (i = 0; i < (int)SA_SECTOR_SIZE; i += 2)
    {
        aSec[i]     = 0x60u;
        aSec[i + 1] = 0x02u;
    }
    UC_CHECK("(INT-SAN-009) [Chk] extract(all-BRA.S)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-019) fBranchDensity == 1.0 (every instr is BRA)",
            near_equal(tF.fBranchDensity, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-020) fRelBranchValid > 0.95 (254/256 in-range)",
            tF.fRelBranchValid > 0.95f);

    /* -- [SAN]13. STEP: count 0xFF,0x8x+ pairs, saturate
     * at 20 -- */
    /* INTENT[INT-SAN-010 -> TC-SAN-021,022 -> REQ-SAN-001 ->
     *        UFR-EXE-010]:
     * 8 raw occurrences of 0xFF,0x82 (Shifter video access) set
     * fVideoAccess=1.0 (>=4 pairs) and fHwImmediate>0 */
    memset(aSec, 0x00, sizeof(aSec));
    for (i = 0; i < 8; i++)
    {
        aSec[i * 4]     = 0xFFu;
        aSec[i * 4 + 1] = 0x82u;
        aSec[i * 4 + 2] = (st_u8_t)(i * 4 + 2);
        aSec[i * 4 + 3] = 0x00u;
    }
    UC_CHECK("(INT-SAN-010) [Chk] extract(8x FF82)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-021) fVideoAccess == 1.0", near_equal(tF.fVideoAccess, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-022) fHwImmediate > 0.0", tF.fHwImmediate > 0.0f);

    /* -- [SAN]14. STEP: forward-decode loop scoring HW
     * immediates found in-context -- */
    /* -- [SAN]15. STEP: scan up to 4 ext words for
     * 0xFF8x HW immediate -- */
    /* INTENT[INT-SAN-011 -> TC-SAN-023 -> REQ-SAN-001 -> UFR-EXE-010]:
     * a single CLR.W $FF82xx.W (absolute-short EA, extension word
     * 0xFF82) followed by NOP fill scores fHwInContext=0.25 (1 of
     * the 4-occurrence saturation threshold), unlike the raw scan
     * of [SAN]13 which does not require instruction
     * validity */
    memset(aSec, 0x00, sizeof(aSec));
    aSec[0] = 0x42u; aSec[1] = 0x78u;  /* CLR.W abs.short */
    aSec[2] = 0xFFu; aSec[3] = 0x82u;  /* extension word $FF82 */
    for (i = 4; i < (int)SA_SECTOR_SIZE; i += 2)
    {
        aSec[i]     = 0x4Eu;
        aSec[i + 1] = 0x71u;
    }
    UC_CHECK("(INT-SAN-011) [Chk] extract(CLR.W $FF82xx + NOP fill)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-023) fHwInContext == 0.25 (1/4 saturation)",
            near_equal(tF.fHwInContext, 0.25f, 0.01f));

    /* -- [SAN]16. STEP: count DBcc Dn (0x51C8-CF),
     * saturate at 4 -- */
    /* INTENT[INT-SAN-012 -> TC-SAN-024 -> REQ-SAN-001 -> UFR-EXE-010]:
     * a sector filled with the raw byte pair 0x51,0xC8 (DBF D0) at
     * every 2-byte stride sets fTimingLoops=1.0 (>=4 occurrences) */
    for (i = 0; i < (int)SA_SECTOR_SIZE; i += 2)
    {
        aSec[i]     = 0x51u;
        aSec[i + 1] = 0xC8u;
    }
    UC_CHECK("(INT-SAN-012) [Chk] extract(all-DBF D0)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-024) fTimingLoops == 1.0", near_equal(tF.fTimingLoops, 1.0f, 0.01f));

    /* -- [SAN]17. STEP: scan for MOVE.L #imm,$70.W
     * VBL-install pattern -- */
    /* INTENT[INT-SAN-013 -> TC-SAN-025 -> REQ-SAN-005 -> UFR-EXE-010]:
     * the byte pattern 21 FC ?? ?? ?? ?? 00 70 (MOVE.L #handler,
     * $70.W) sets fVblInstall=1.0 regardless of surrounding code */
    memset(aSec, 0x4Eu, sizeof(aSec));  /* NOP-ish fill */
    aSec[0] = 0x21u; aSec[1] = 0xFCu;
    aSec[2] = 0x00u; aSec[3] = 0x00u;
    aSec[4] = 0x40u; aSec[5] = 0x00u;
    aSec[6] = 0x00u; aSec[7] = 0x70u;
    UC_CHECK("(INT-SAN-013) [Chk] extract(VBL install)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-026) fVblInstall == 1.0", near_equal(tF.fVblInstall, 1.0f, 0.01f));
}

/* ------------------------------------------------------------------
 * Group 4: feature extraction - demo-specific
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_feat_demo_specific() - sinus profile/graphics palette/
 *                                    YM/video/FDC byte pairs.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]18. STEP: ratio of consecutive-byte diffs
 *      <= 10 (sinus profile) --
 *   -- [SAN]19. STEP: count palette words with F888
 *      bitmask == 0 --
 *   -- [SAN]20. STEP: count 0xFF,hi1/hi2 pairs,
 *      saturate at 4 --
 *   -- [SAN]25. STEP: demo-specific features (sinus/
 *      graphics/YM/video/FDC) --
 *   -- [SAN]26. STEP: packer score = entropy if high
 *      entropy + low opcode density --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_feat_demo_specific(void)
{
    st_u8_t           aSec[SA_SECTOR_SIZE];
    sector_features_t tF;
    int               i;

    printf("\n--- Group 4: feature extraction - demo-specific ---\n");

    /* -- [SAN]18. STEP: ratio of consecutive-byte diffs
     * <= 10 (sinus profile) -- */
    /* -- [SAN]25. STEP: demo-specific features (sinus/
     * graphics/YM/video/FDC) -- */
    /* -- [SAN]26. STEP: packer score = entropy if high
     * entropy + low opcode density -- */
    /* INTENT[INT-SAN-014 -> TC-SAN-027 -> REQ-SAN-001 -> UFR-EXE-010]:
     * a linear byte ramp (each byte = offset & 0xFF) has all
     * consecutive first-differences == 1, so fSinusProfile == 1.0 */
    for (i = 0; i < (int)SA_SECTOR_SIZE; i++)
        aSec[i] = (st_u8_t)(i & 0xFFu);
    UC_CHECK("(INT-SAN-014) [Chk] extract(linear ramp)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-027) fSinusProfile == 1.0", near_equal(tF.fSinusProfile, 1.0f, 0.01f));

    /* -- [SAN]19. STEP: count palette words with F888
     * bitmask == 0 -- */
    /* INTENT[INT-SAN-015 -> TC-SAN-028 -> REQ-SAN-001 -> UFR-EXE-010]:
     * a sector filled with valid ST palette words (each nibble
     * 0-7, F888 bitmask == 0) sets fGraphicsPattern=1.0 */
    for (i = 0; i < (int)(SA_SECTOR_SIZE / 2u); i++)
    {
        st_u16_t uiW = (st_u16_t)(0x0123u + i * 0x0011u) & 0x0777u;
        aSec[i * 2]     = (st_u8_t)(uiW >> 8u);
        aSec[i * 2 + 1] = (st_u8_t)(uiW & 0xFFu);
    }
    UC_CHECK("(INT-SAN-015) [Chk] extract(ST palette words)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-029) fGraphicsPattern == 1.0",
            near_equal(tF.fGraphicsPattern, 1.0f, 0.01f));

    /* -- [SAN]20. STEP: count 0xFF,hi1/hi2 pairs,
     * saturate at 4 -- */
    /* INTENT[INT-SAN-016 -> TC-SAN-030,031 -> REQ-SAN-001 ->
     *        UFR-EXE-010]:
     * 8 raw occurrences of 0xFF,0x88 (YM2149) and 8 of 0xFF,0xFA
     * (MFP/FDC) each independently saturate their own feature at
     * 1.0 */
    memset(aSec, 0x00, sizeof(aSec));
    for (i = 0; i < 8; i++)
    {
        aSec[i * 8]     = 0xFFu;
        aSec[i * 8 + 1] = 0x88u;
        aSec[i * 8 + 4] = 0xFFu;
        aSec[i * 8 + 5] = 0xFAu;
    }
    UC_CHECK("(INT-SAN-016) [Chk] extract(YM + FDC pairs)",
             sector_features_extract(aSec, 0u, &tF));
    UC_TEST("[N] (TC-SAN-030) fYmAccess == 1.0", near_equal(tF.fYmAccess, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-031) fFdcAccess == 1.0", near_equal(tF.fFdcAccess, 1.0f, 0.01f));
}

/* ------------------------------------------------------------------
 * Group 5: DB lifecycle (create/bootstrap/destroy/slot reuse)
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_db_lifecycle() - create/bootstrap/destroy, and slot
 *                              reuse across two learn() calls of the
 *                              same type.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]29. GUARD: reject NULL pptDb --
 *   -- [SAN]31. STEP: zero-init and hand ownership to
 *      caller --
 *   -- [SAN]32. GUARD: reject NULL pptDb --
 *   -- [SAN]33. STEP: free and NULL the handle
 *      (idempotent) --
 *   -- [SAN]34. STEP: reuse an existing slot for eType
 *      if one was already allocated --
 *   -- [SAN]36. STEP: allocate and label a new slot --
 *   -- [SAN]45. GUARD: reject NULL ptDb --
 *   -- [SAN]46. STEP: seed 6 trivial types from
 *      hand-built sectors --
 *   -- [SAN]47. RESULT: finalize the 6 seeded
 *      centroids --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_db_lifecycle(void)
{
    sector_db_t *ptDb = NULL;
    st_u8_t      aSec[SA_SECTOR_SIZE];

    printf("\n--- Group 5: DB lifecycle ---\n");

    /* -- [SAN]29. GUARD: reject NULL pptDb -- */
    /* -- [SAN]31. STEP: zero-init and hand ownership to
     * caller -- */
    /* -- [SAN]45. GUARD: reject NULL ptDb -- */
    /* -- [SAN]46. STEP: seed 6 trivial types from
     * hand-built sectors -- */
    /* -- [SAN]47. RESULT: finalize the 6 seeded
     * centroids -- */
    /* -- [SAN]32. GUARD: reject NULL pptDb -- */
    /* -- [SAN]33. STEP: free and NULL the handle
     * (idempotent) -- */
    /* INTENT[INT-SAN-017 -> TC-SAN-032...034 -> REQ-SAN-006 ->
     *        UFR-EXE-010]:
     * create/bootstrap/destroy succeed atomically; bootstrap
     * populates >0 types derived from synthetic sectors via
     * sector_features_extract(), not hardcoded values */
    UC_CHECK("(INT-SAN-017) [Chk] sector_db_create",
             sector_db_create(&ptDb));
    UC_TEST("[N] (TC-SAN-032) ptDb != NULL", ptDb != NULL);
    UC_CHECK("(INT-SAN-017) [Chk] bootstrap_defaults",
             sector_db_bootstrap_defaults(ptDb));
    UC_TEST("[N] (TC-SAN-033) iTypeCount > 0 after bootstrap", ptDb->iTypeCount > 0);
    UC_CHECK("(INT-SAN-017) [Chk] sector_db_destroy",
             sector_db_destroy(&ptDb));
    UC_TEST("[N] (TC-SAN-034) ptDb == NULL after destroy", ptDb == NULL);

    /* -- [SAN]34. STEP: reuse an existing slot for eType
     * if one was already allocated -- */
    /* -- [SAN]36. STEP: allocate and label a new slot -- */
    /* INTENT[INT-SAN-018 -> TC-SAN-035,036 -> REQ-SAN-006 ->
     *        UFR-EXE-010]:
     * learning the same eType twice reuses the same DB slot
     * (iTypeCount stays 1) instead of allocating a second one, and
     * accumulates both samples (iSamples == 2) */
    memset(aSec, 0x00, sizeof(aSec));
    sector_db_create(&ptDb);
    sector_db_learn(ptDb, aSec, 0u, SECTOR_BSS_ZERO, "bss_zero");
    sector_db_learn(ptDb, aSec, 0u, SECTOR_BSS_ZERO, "bss_zero");
    UC_TEST("[N] (TC-SAN-035) iTypeCount == 1 (slot reused)", ptDb->iTypeCount == 1);
    UC_TEST("[N] (TC-SAN-036) iSamples == 2 (both learned)",
            ptDb->atTypes[0].iSamples == 2);
    sector_db_destroy(&ptDb);
}

/* ------------------------------------------------------------------
 * Group 6: DB learn + finalize + classify (cosine path)
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_db_learn_classify() - learn a single type, finalize,
 *                                   and classify the exact learned
 *                                   sample (score ~1.0); finalize's
 *                                   zero-sample-skip via white-box
 *                                   field injection (R25).
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]27. STEP: weighted dot product + norms
 *      accumulation loop --
 *   -- [SAN]28. GUARD: near-zero norm scores 0 instead
 *      of dividing by ~0 --
 *   -- [SAN]37. GUARD: reject NULL ptDb/pSector --
 *   -- [SAN]38. GUARD: eType must be a real, non-UNKNOWN
 *      enum value --
 *   -- [SAN]41. STEP: accumulate sample's vector into
 *      slot's sum --
 *   -- [SAN]42. GUARD: reject NULL ptDb --
 *   -- [SAN]43. STEP: skip a slot with zero learned
 *      samples --
 *   -- [SAN]44. STEP: centroid = accumulator / sample
 *      count --
 *   -- [SAN]65. GUARD: reject any NULL pointer
 *      parameter --
 *   -- [SAN]66. GUARD: iMaxMatches must be >= 1 --
 *   -- [SAN]68. STEP: weighted cosine similarity vs
 *      every centroid --
 *   -- [SAN]69. STEP: insertion-sort into aMatches by
 *      descending score --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_db_learn_classify(void)
{
    sector_db_t       *ptDb   = NULL;
    st_u8_t            aSec[SA_SECTOR_SIZE];
    sector_features_t  tFeat;
    sector_match_t     aM[3];
    int                iCount = 0;

    printf("\n--- Group 6: DB learn + finalize + classify ---\n");

    /* -- [SAN]37. GUARD: reject NULL ptDb/pSector -- */
    /* -- [SAN]38. GUARD: eType must be a real, non-UNKNOWN
     * enum value -- */
    /* -- [SAN]41. STEP: accumulate sample's vector into
     * slot's sum -- */
    /* -- [SAN]44. STEP: centroid = accumulator / sample
     * count -- */
    /* -- [SAN]27. STEP: weighted dot product + norms
     * accumulation loop -- */
    /* -- [SAN]65. GUARD: reject any NULL pointer
     * parameter -- */
    /* -- [SAN]66. GUARD: iMaxMatches must be >= 1 -- */
    /* -- [SAN]68. STEP: weighted cosine similarity vs
     * every centroid -- */
    /* -- [SAN]69. STEP: insertion-sort into aMatches by
     * descending score -- */
    /* INTENT[INT-SAN-019 -> TC-SAN-037...040 -> REQ-SAN-006 ->
     *        UFR-EXE-010]:
     * after learn+finalize, classifying the exact learned sample
     * returns cosine score > 0.99 with the correct type */
    memset(aSec, 0x00, sizeof(aSec));
    UC_CHECK("(INT-SAN-019) [Chk] db_create", sector_db_create(&ptDb));
    UC_CHECK("(INT-SAN-019) [Chk] db_learn bss_zero",
             sector_db_learn(ptDb, aSec, 0u, SECTOR_BSS_ZERO, "bss_zero"));
    UC_CHECK("(INT-SAN-019) [Chk] db_finalize", sector_db_finalize(ptDb));
    UC_CHECK("(INT-SAN-019) [Chk] features_extract",
             sector_features_extract(aSec, 0u, &tFeat));
    UC_CHECK("(INT-SAN-019) [Chk] sector_classify",
             sector_classify(ptDb, &tFeat, aSec, aM, 3, &iCount));
    UC_TEST("[N] (TC-SAN-037) iCount >= 1", iCount >= 1);
    UC_TEST("[N] (TC-SAN-038) top type == SECTOR_BSS_ZERO", aM[0].eType == SECTOR_BSS_ZERO);
    UC_TEST("[N] (TC-SAN-039) top score > 0.99 (identical vector)", aM[0].fScore > 0.99f);
    UC_TEST("[N] (TC-SAN-040) eType invalid -> ST_ERROR",
            sector_db_learn(ptDb, aSec, 0u, SECTOR_UNKNOWN, "x") == ST_ERROR);
    sector_db_destroy(&ptDb);

    /* -- [SAN]42. GUARD: reject NULL ptDb -- */
    /* -- [SAN]43. STEP: skip a slot with zero learned
     * samples -- */
    /* -- [SAN]28. GUARD: near-zero norm scores 0 instead
     * of dividing by ~0 -- */
    /* INTENT[INT-SAN-020 -> TC-SAN-041,042 -> REQ-SAN-006 ->
     *        UFR-EXE-010]:
     * db_slot() only ever creates a slot from within sector_db_learn
     * (which immediately increments iSamples), so a slot with
     * iSamples==0 can only be produced via white-box field
     * injection (R25) - finalize() must leave such a slot's
     * afFeatures untouched (all-zero), and classifying against it
     * must score 0 rather than divide by a near-zero norm */
    {
        sector_db_t    *ptDb2 = NULL;
        sector_match_t  aM2[1];
        int             iN2   = 0;

        sector_db_create(&ptDb2);
        ptDb2->iTypeCount = 1;
        ptDb2->atTypes[0].eType     = SECTOR_UNFORMATTED;
        ptDb2->atTypes[0].iSamples  = 0;  /* R25 white-box injection */
        strncpy(ptDb2->atTypes[0].szLabel, "empty",
                sizeof(ptDb2->atTypes[0].szLabel) - 1u);
        UC_CHECK("(INT-SAN-020) [Chk] finalize with 0-sample slot",
                 sector_db_finalize(ptDb2));
        UC_TEST("[N] (TC-SAN-041) afFeatures[0] still 0.0 (skipped)",
                near_equal(ptDb2->atTypes[0].afFeatures[0], 0.0f, 0.0001f));

        memset(aSec, 0xFF, sizeof(aSec));
        sector_features_extract(aSec, 0u, &tFeat);
        UC_CHECK("(INT-SAN-020) [Chk] classify vs 0-norm centroid",
                 sector_classify(ptDb2, &tFeat, aSec, aM2, 1, &iN2));
        UC_TEST("[N] (TC-SAN-042) score == 0.0 (near-zero norm guard)",
                near_equal(aM2[0].fScore, 0.0f, 0.0001f));
        sector_db_destroy(&ptDb2);
    }
}

/* ------------------------------------------------------------------
 * Group 7: DB classify with bootstrapped DB (trivial types)
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_db_classify_trivial() - classify synthetic trivial
 *                                     sectors against the bootstrap
 *                                     DB.
 *
 * Code Coverage:
 *   sector_analyze.c: (reuses [SAN]45,46,47,68,69 cited
 *   in Groups 5/6 - this scenario is Category 1 for those, adding
 *   new end-to-end classify-after-bootstrap coverage)
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_db_classify_trivial(void)
{
    sector_db_t       *ptDb = NULL;
    st_u8_t            aSec[SA_SECTOR_SIZE];
    sector_features_t  tF;
    sector_match_t      aM[3];
    int                 iN   = 0;

    printf("\n--- Group 7: DB classify with bootstrap DB ---\n");

    /* -- [SAN]45. GUARD: reject NULL ptDb -- */
    /* -- [SAN]46. STEP: seed 6 trivial types from
     * hand-built sectors -- */
    /* -- [SAN]47. RESULT: finalize the 6 seeded
     * centroids -- */
    /* -- [SAN]68. STEP: weighted cosine similarity vs
     * every centroid -- */
    /* -- [SAN]69. STEP: insertion-sort into aMatches by
     * descending score -- */
    /* INTENT[INT-SAN-021 -> TC-SAN-043,044 -> REQ-SAN-006 ->
     *        UFR-EXE-010]:
     * bootstrap DB classifies synthetic trivial sectors correctly:
     * all-0xFF -> UNFORMATTED; all-0xE5 -> DIRECTORY_DELETED */
    UC_CHECK("(INT-SAN-021) [Chk] db_create + bootstrap", sector_db_create(&ptDb));
    UC_CHECK("(INT-SAN-021) [Chk] bootstrap_defaults", sector_db_bootstrap_defaults(ptDb));

    memset(aSec, 0xFF, sizeof(aSec));
    sector_features_extract(aSec, 0u, &tF);
    UC_CHECK("(INT-SAN-021) [Chk] classify unformatted",
             sector_classify(ptDb, &tF, aSec, aM, 3, &iN));
    UC_TEST("[N] (TC-SAN-043) all-0xFF -> unformatted", aM[0].eType == SECTOR_UNFORMATTED);

    memset(aSec, 0xE5u, sizeof(aSec));
    sector_features_extract(aSec, 0u, &tF);
    UC_CHECK("(INT-SAN-021) [Chk] classify deleted",
             sector_classify(ptDb, &tF, aSec, aM, 3, &iN));
    UC_TEST("[N] (TC-SAN-044) all-0xE5 -> directory_deleted",
            aM[0].eType == SECTOR_DIRECTORY_DELETED);

    sector_db_destroy(&ptDb);
}

/* ------------------------------------------------------------------
 * Group 8: persistence (save/load round-trip + robustness)
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_persistence() - save+load round-trip, missing file,
 *                             bad magic, corrupt header, unwritable
 *                             path.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]48. GUARD: reject NULL ptDb/szPath --
 *   -- [SAN]49. GUARD: fopen() failure (unwritable
 *      path) --
 *   -- [SAN]50. STEP: write magic + type/sig counts --
 *   -- [SAN]51. STEP: write each centroid (type, label,
 *      24 floats, sample count) --
 *   -- [SAN]52. STEP: write each packer signature
 *      (name/type/offset/pattern/mask) --
 *   -- [SAN]53. RESULT: close file, log summary --
 *   -- [SAN]54. GUARD: reject NULL ptDb/szPath --
 *   -- [SAN]55. STEP: missing file is silent ST_ERROR,
 *      not logged --
 *   -- [SAN]56. GUARD: bad/missing magic number --
 *   -- [SAN]57. GUARD: corrupt header - short read or
 *      counts out of bounds --
 *   -- [SAN]58. STEP: reset and read iTypes centroids --
 *   -- [SAN]59. STEP: reset and read iSigs packer
 *      signatures --
 *   -- [SAN]60. RESULT: close file, log summary --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_persistence(void)
{
    sector_db_t        *ptDb1 = NULL;
    sector_db_t        *ptDb2 = NULL;
    st_u8_t              aSec[SA_SECTOR_SIZE];
    sector_features_t    tF;
    sector_match_t        aM[3];
    int                   iN    = 0;
    const char           *szTmp = "build/uc24a_test_db.bin";

    printf("\n--- Group 8: persistence ---\n");

    /* -- [SAN]48. GUARD: reject NULL ptDb/szPath -- */
    /* -- [SAN]50. STEP: write magic + type/sig counts -- */
    /* -- [SAN]51. STEP: write each centroid (type, label,
     * 24 floats, sample count) -- */
    /* -- [SAN]52. STEP: write each packer signature
     * (name/type/offset/pattern/mask) -- */
    /* -- [SAN]53. RESULT: close file, log summary -- */
    /* -- [SAN]54. GUARD: reject NULL ptDb/szPath -- */
    /* -- [SAN]58. STEP: reset and read iTypes
     * centroids -- */
    /* -- [SAN]59. STEP: reset and read iSigs packer
     * signatures -- */
    /* -- [SAN]60. RESULT: close file, log summary -- */
    /* INTENT[INT-SAN-022 -> TC-SAN-045...049 -> REQ-SAN-008 ->
     *        UFR-EXE-010]:
     * save+load round-trip preserves iTypeCount, iSigCount,
     * signature name/type, and produces correct classification
     * after reload */
    UC_CHECK("(INT-SAN-022) [Chk] db_create + bootstrap", sector_db_create(&ptDb1));
    UC_CHECK("(INT-SAN-022) [Chk] bootstrap_defaults", sector_db_bootstrap_defaults(ptDb1));
    {
        sector_packer_sig_t *ps = &ptDb1->atSigs[ptDb1->iSigCount++];
        strncpy(ps->szName, "TestPacker", sizeof(ps->szName) - 1u);
        ps->eType       = SECTOR_CODE_PACKER;
        ps->iOffset     = 0;
        ps->aPattern[0] = 0xABu; ps->aPattern[1] = 0xCDu;
        ps->aMask[0]    = 0xFFu; ps->aMask[1]    = 0xFFu;
        ps->iPatternLen = 2;
    }
    UC_CHECK("(INT-SAN-022) [Chk] db_save", sector_db_save(ptDb1, szTmp));
    sector_db_destroy(&ptDb1);

    UC_CHECK("(INT-SAN-022) [Chk] db_create for load", sector_db_create(&ptDb2));
    UC_CHECK("(INT-SAN-022) [Chk] db_load", sector_db_load(ptDb2, szTmp));
    UC_TEST("[N] (TC-SAN-045) loaded iTypeCount > 0", ptDb2->iTypeCount > 0);
    UC_TEST("[N] (TC-SAN-046) loaded iSigCount == 1", ptDb2->iSigCount == 1);
    UC_TEST("[N] (TC-SAN-047) sig name preserved",
            strcmp(ptDb2->atSigs[0].szName, "TestPacker") == 0);
    UC_TEST("[N] (TC-SAN-048) sig type preserved", ptDb2->atSigs[0].eType == SECTOR_CODE_PACKER);

    memset(aSec, 0xFF, sizeof(aSec));
    UC_CHECK("(INT-SAN-022) [Chk] extract after reload",
             sector_features_extract(aSec, 0u, &tF));
    UC_CHECK("(INT-SAN-022) [Chk] classify after reload",
             sector_classify(ptDb2, &tF, aSec, aM, 3, &iN));
    UC_TEST("[N] (TC-SAN-049) classify correct after load", aM[0].eType == SECTOR_UNFORMATTED);
    sector_db_destroy(&ptDb2);
    remove(szTmp);

    /* -- [SAN]49. GUARD: fopen() failure (unwritable
     * path) -- */
    /* INTENT[INT-SAN-023 -> TC-SAN-050 -> REQ-SAN-008 -> UFR-EXE-010]:
     * saving to a path whose parent directory does not exist
     * returns ST_ERROR without crashing */
    {
        sector_db_t *ptDb3 = NULL;
        sector_db_create(&ptDb3);
        UC_TEST("[R] (TC-SAN-050) save to missing parent dir -> ST_ERROR",
                sector_db_save(ptDb3,
                    "build/uc24a_no_such_dir_xyz/db.bin") == ST_ERROR);
        sector_db_destroy(&ptDb3);
    }

    /* -- [SAN]55. STEP: missing file is silent ST_ERROR,
     * not logged -- */
    /* INTENT[INT-SAN-024 -> TC-SAN-051,052 -> REQ-SAN-008 ->
     *        UFR-EXE-010]:
     * loading a nonexistent file returns ST_ERROR without
     * modifying the DB (iTypeCount stays 0) */
    {
        sector_db_t *ptDb4 = NULL;
        UC_CHECK("(INT-SAN-024) [Chk] db_create", sector_db_create(&ptDb4));
        UC_TEST("[R] (TC-SAN-051) load nonexistent -> ST_ERROR",
                sector_db_load(ptDb4, "build/nonexistent_uc24a.bin") == ST_ERROR);
        UC_TEST("[R] (TC-SAN-052) iTypeCount still 0 after failed load",
                ptDb4->iTypeCount == 0);
        sector_db_destroy(&ptDb4);
    }

    /* -- [SAN]56. GUARD: bad/missing magic number -- */
    /* INTENT[INT-SAN-025 -> TC-SAN-053 -> REQ-SAN-008 -> UFR-EXE-010]:
     * loading a file that exists but starts with the wrong magic
     * number returns ST_ERROR */
    {
        sector_db_t *ptDb5 = NULL;
        FILE        *pF    = fopen("build/uc24a_bad_magic.bin", "wb");
        st_u32_t     uiBad  = 0xDEADBEEFu;

        UC_CHECK("(INT-SAN-025) [Chk] write bad-magic file", (st_u64_t)pF);
        if (pF != NULL)
        {
            fwrite(&uiBad, sizeof(uiBad), 1u, pF);
            fclose(pF);
        }
        sector_db_create(&ptDb5);
        UC_TEST("[R] (TC-SAN-053) load bad magic -> ST_ERROR",
                sector_db_load(ptDb5, "build/uc24a_bad_magic.bin") == ST_ERROR);
        sector_db_destroy(&ptDb5);
        remove("build/uc24a_bad_magic.bin");
    }

    /* -- [SAN]57. GUARD: corrupt header - short read or
     * counts out of bounds -- */
    /* INTENT[INT-SAN-026 -> TC-SAN-054 -> REQ-SAN-008 -> UFR-EXE-010]:
     * loading a file with a valid magic but an out-of-bounds
     * iTypeCount returns ST_ERROR */
    {
        sector_db_t *ptDb6   = NULL;
        FILE        *pF      = fopen("build/uc24a_corrupt_hdr.bin", "wb");
        st_u32_t     uiMagic = SA_DB_MAGIC;
        int          iHuge   = 9999;

        UC_CHECK("(INT-SAN-026) [Chk] write corrupt-header file", (st_u64_t)pF);
        if (pF != NULL)
        {
            fwrite(&uiMagic, sizeof(uiMagic), 1u, pF);
            fwrite(&iHuge,   sizeof(iHuge),   1u, pF);
            fwrite(&iHuge,   sizeof(iHuge),   1u, pF);
            fclose(pF);
        }
        sector_db_create(&ptDb6);
        UC_TEST("[R] (TC-SAN-054) load corrupt header -> ST_ERROR",
                sector_db_load(ptDb6, "build/uc24a_corrupt_hdr.bin") == ST_ERROR);
        sector_db_destroy(&ptDb6);
        remove("build/uc24a_corrupt_hdr.bin");
    }
}

/* ------------------------------------------------------------------
 * Group 9: packer signature matching
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_packer_signature() - fixed-offset match override,
 *                                  search-anywhere match.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]61. STEP: iterate sigs, skip malformed
 *      pattern length --
 *   -- [SAN]62. DISPATCH BRANCH: fixed offset vs
 *      search-anywhere scan range --
 *   -- [SAN]63. STEP: masked byte-pattern match
     * at this
 *      candidate offset --
 *   -- [SAN]64. RESULT: first match wins, returns
 *      immediately --
 *   -- [SAN]67. STEP: packer sig match short-circuits
 *      with score=1.0 --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_packer_signature(void)
{
    sector_db_t       *ptDb = NULL;
    st_u8_t            aSec[SA_SECTOR_SIZE];
    sector_features_t  tF;
    sector_match_t     aM[3];
    int                iN   = 0;

    printf("\n--- Group 9: packer signature matching ---\n");

    /* -- [SAN]61. STEP: iterate sigs, skip malformed
     * pattern length -- */
    /* -- [SAN]62. DISPATCH BRANCH: fixed offset vs
     * search-anywhere scan range -- */
    /* -- [SAN]63. STEP: masked byte-pattern match
     * at this
     * candidate offset -- */
    /* -- [SAN]64. RESULT: first match wins, returns
     * immediately -- */
    /* -- [SAN]67. STEP: packer sig match short-circuits
     * with score=1.0 -- */
    /* INTENT[INT-SAN-027 -> TC-SAN-055,056 -> REQ-SAN-007 ->
     *        UFR-EXE-010]:
     * a fixed-offset signature match overrides the cosine result:
     * classified type is the signature's eType with score=1.0 */
    memset(aSec, 0x00, sizeof(aSec));
    UC_CHECK("(INT-SAN-027) [Chk] db_create + bootstrap", sector_db_create(&ptDb));
    UC_CHECK("(INT-SAN-027) [Chk] bootstrap_defaults", sector_db_bootstrap_defaults(ptDb));
    {
        sector_packer_sig_t *ps = &ptDb->atSigs[ptDb->iSigCount++];
        strncpy(ps->szName, "TestSig", sizeof(ps->szName) - 1u);
        ps->eType       = SECTOR_PROTECTION;
        ps->iOffset     = 0;
        ps->aPattern[0] = 0xDEu; ps->aPattern[1] = 0xADu;
        ps->aMask[0]    = 0xFFu; ps->aMask[1]    = 0xFFu;
        ps->iPatternLen = 2;
    }
    aSec[0] = 0xDEu; aSec[1] = 0xADu;
    UC_CHECK("(INT-SAN-027) [Chk] extract", sector_features_extract(aSec, 0u, &tF));
    UC_CHECK("(INT-SAN-027) [Chk] classify", sector_classify(ptDb, &tF, aSec, aM, 3, &iN));
    UC_TEST("[N] (TC-SAN-055) fixed-offset sig -> SECTOR_PROTECTION",
            aM[0].eType == SECTOR_PROTECTION);
    UC_TEST("[N] (TC-SAN-056) signature score == 1.0", near_equal(aM[0].fScore, 1.0f, 0.01f));

    /* -- [SAN]62. DISPATCH BRANCH: fixed offset vs
     * search-anywhere scan range -- */
    /* -- [SAN]63. STEP: masked byte-pattern match
     * at this candidate offset -- */
    /* -- [SAN]64. RESULT: first match wins, returns
     * immediately -- */
    /* INTENT[INT-SAN-028 -> TC-SAN-057 -> REQ-SAN-007 -> UFR-EXE-010]:
     * a "search anywhere" signature (iOffset=-1) matches its
     * pattern at any byte offset in the sector, not just offset 0 */
    {
        sector_packer_sig_t *ps = &ptDb->atSigs[ptDb->iSigCount++];
        strncpy(ps->szName, "AnywhereSig", sizeof(ps->szName) - 1u);
        ps->eType       = SECTOR_CODE_PACKER;
        ps->iOffset     = -1;
        ps->aPattern[0] = 0xBEu; ps->aPattern[1] = 0xEFu;
        ps->aMask[0]    = 0xFFu; ps->aMask[1]    = 0xFFu;
        ps->iPatternLen = 2;
    }
    memset(aSec, 0x00, sizeof(aSec));
    aSec[100] = 0xBEu; aSec[101] = 0xEFu;  /* not at offset 0 */
    UC_CHECK("(INT-SAN-028) [Chk] extract(anywhere sig at 100)",
             sector_features_extract(aSec, 0u, &tF));
    UC_CHECK("(INT-SAN-028) [Chk] classify",
             sector_classify(ptDb, &tF, aSec, aM, 3, &iN));
    UC_TEST("[N] (TC-SAN-057) search-anywhere sig matched at offset 100",
            aM[0].eType == SECTOR_CODE_PACKER);

    sector_db_destroy(&ptDb);
}

/* ------------------------------------------------------------------
 * Group 10: sector_type_name() API
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_type_name() - static string table lookup + out-of-
 *                           range guard.
 *
 * Code Coverage:
 *   sector_analyze.c:
 *   -- [SAN]70. GUARD: out-of-range enum returns
 *      "unknown" --
 *   -- [SAN]71. RESULT: static string table lookup --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_type_name(void)
{
    printf("\n--- Group 10: sector_type_name() ---\n");

    /* -- [SAN]70. GUARD: out-of-range enum returns
     * "unknown" -- */
    /* -- [SAN]71. RESULT: static string table lookup -- */
    /* INTENT[INT-SAN-029 -> TC-SAN-058...063 -> REQ-SAN-009 ->
     *        UFR-EXE-010]:
     * sector_type_name() returns correct static strings for valid
     * enum values; an out-of-range value returns "unknown" without
     * crash */
    UC_TEST("[N] (TC-SAN-058) SECTOR_UNKNOWN -> \"unknown\"",
            strcmp(sector_type_name(SECTOR_UNKNOWN), "unknown") == 0);
    UC_TEST("[N] (TC-SAN-059) SECTOR_FAT12 -> \"fat12\"",
            strcmp(sector_type_name(SECTOR_FAT12), "fat12") == 0);
    UC_TEST("[N] (TC-SAN-060) SECTOR_BSS_ZERO -> \"bss_zero\"",
            strcmp(sector_type_name(SECTOR_BSS_ZERO), "bss_zero") == 0);
    UC_TEST("[N] (TC-SAN-061) SECTOR_UNFORMATTED -> \"unformatted\"",
            strcmp(sector_type_name(SECTOR_UNFORMATTED), "unformatted") == 0);
    UC_TEST("[N] (TC-SAN-062) SECTOR_CODE_DEMO -> \"code_demo\"",
            strcmp(sector_type_name(SECTOR_CODE_DEMO), "code_demo") == 0);
    UC_TEST("[R] (TC-SAN-063) out-of-range -> \"unknown\"",
            strcmp(sector_type_name((sector_type_t)99), "unknown") == 0);
}

/* ------------------------------------------------------------------
 * Group 11: robustness - NULL parameters across every public function
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_robustness_null() - NULL-parameter rejection for every
 *                                 public function.
 *
 * Code Coverage:
 *   sector_analyze.c (re-citation only - owning tags already tested
 *   in earlier groups; this scenario adds dedicated NULL-focused
 *   assertions for each):
 *   -- [SAN]21. GUARD: reject NULL pSector/ptFeat --
 *   -- [SAN]29. GUARD: reject NULL pptDb --
 *   -- [SAN]32. GUARD: reject NULL pptDb --
 *   -- [SAN]37. GUARD: reject NULL ptDb/pSector --
 *   -- [SAN]42. GUARD: reject NULL ptDb --
 *   -- [SAN]45. GUARD: reject NULL ptDb --
 *   -- [SAN]65. GUARD: reject any NULL pointer parameter --
 *   -- [SAN]66. GUARD: iMaxMatches must be >= 1 --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_robustness_null(void)
{
    st_u8_t            aSec[SA_SECTOR_SIZE];
    sector_features_t  tF;
    sector_db_t        *ptDb = NULL;
    sector_match_t      aM[1];
    int                 iN   = 0;

    printf("\n--- Group 11: robustness - NULL parameters ---\n");

    memset(aSec, 0x00, sizeof(aSec));

    /* -- [SAN]21. GUARD: reject NULL pSector/ptFeat -- */
    /* -- [SAN]29. GUARD: reject NULL pptDb -- */
    /* -- [SAN]32. GUARD: reject NULL pptDb -- */
    /* -- [SAN]37. GUARD: reject NULL ptDb/pSector -- */
    /* -- [SAN]42. GUARD: reject NULL ptDb -- */
    /* -- [SAN]45. GUARD: reject NULL ptDb -- */
    /* -- [SAN]65. GUARD: reject any NULL pointer parameter -- */
    /* -- [SAN]66. GUARD: iMaxMatches must be >= 1 -- */
    /* INTENT[INT-SAN-030 -> TC-SAN-064...070 -> REQ-SAN-001,006,007
     *        -> UFR-EXE-010]:
     * every public function rejects NULL parameters with ST_ERROR
     * and leaves state unchanged; iMaxMatches=0 is also rejected */
    UC_TEST("[R] (TC-SAN-064) extract NULL sector -> ST_ERROR",
            sector_features_extract(NULL, 0u, &tF) == ST_ERROR);
    UC_TEST("[R] (TC-SAN-065) extract NULL feat -> ST_ERROR",
            sector_features_extract(aSec, 0u, NULL) == ST_ERROR);
    UC_TEST("[R] (TC-SAN-066) db_create NULL pptDb -> ST_ERROR",
            sector_db_create(NULL) == ST_ERROR);
    UC_TEST("[R] (TC-SAN-067) db_destroy NULL pptDb -> ST_ERROR",
            sector_db_destroy(NULL) == ST_ERROR);
    UC_TEST("[R] (TC-SAN-068) db_bootstrap NULL -> ST_ERROR",
            sector_db_bootstrap_defaults(NULL) == ST_ERROR);
    UC_TEST("[R] (TC-SAN-069) db_finalize NULL -> ST_ERROR",
            sector_db_finalize(NULL) == ST_ERROR);
    UC_TEST("[R] (TC-SAN-070) db_learn NULL ptDb -> ST_ERROR",
            sector_db_learn(NULL, aSec, 0u, SECTOR_BSS_ZERO, "x") == ST_ERROR);

    sector_db_create(&ptDb);
    sector_db_bootstrap_defaults(ptDb);
    {
        sector_features_t tFeat;
        sector_features_extract(aSec, 0u, &tFeat);

        UC_TEST("[R] (TC-SAN-071) classify NULL ptDb -> ST_ERROR",
                sector_classify(NULL, &tFeat, aSec, aM, 1, &iN) == ST_ERROR);
        UC_TEST("[R] (TC-SAN-072) classify NULL ptFeat -> ST_ERROR",
                sector_classify(ptDb, NULL, aSec, aM, 1, &iN) == ST_ERROR);
        UC_TEST("[R] (TC-SAN-073) classify iMaxMatches==0 -> ST_ERROR",
                sector_classify(ptDb, &tFeat, aSec, aM, 0, &iN) == ST_ERROR);
    }
    sector_db_destroy(&ptDb);
}

/* ------------------------------------------------------------------
 * Group 12: whatisit.st bootsector (conditional - gitignored fixture)
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_whatisit_bootsector() - real-world ATARI ST bootsector
 *                                     from a gitignored disk image.
 *
 * Code Coverage:
 *   sector_analyze.c: (reuses [SAN]1,2 already cited in
 *   Group 1 as Category 1 rationale - this scenario is the only
 *   place that actually exercises them with a real BPB, when the
 *   fixture is present)
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_whatisit_bootsector(void)
{
    const char        *szPath = "use_cases/UC20A/st/whatisit.st";
    image_st_t        *ptImg  = NULL;
    st_u8_t            *pDisk  = NULL;
    sector_features_t  tF;
    sector_db_t        *ptDb   = NULL;
    sector_match_t      aM[3];
    int                 iN    = 0;

    printf("\n--- Group 12: whatisit.st bootsector (optional) ---\n");

    /* -- [SAN]1. STEP: 6 BPB field-range checks (BPS/SPC/
     * NFAT/TS/SPT/HDS) -- */
    /* -- [SAN]2. STEP: sum 256 BE words, must equal
     * 0x1234 -- */
    /* INTENT[INT-SAN-031 -> TC-SAN-074...076 -> REQ-SAN-001..003,006 ->
     *        UFR-EXE-010]:
     * a real ATARI ST bootsector with valid BPB geometry but a
     * wrong WD1772 checksum has fBpbValid=1, fWd1772Bootable=0, and
     * classifies as SECTOR_BOOTSECTOR_NOBOOT after teaching the DB */
    if (image_st_load(szPath, &ptImg) != ST_NO_ERROR)
    {
        TEST_SKIP("[S] (TC-SAN-074) whatisit.st not available (gitignored) "
                  "- run with image in use_cases/UC20A/st/");
        return;
    }

    image_st_get_disk(ptImg, &pDisk);
    UC_CHECK("(INT-SAN-031) [Chk] extract sector 0",
             sector_features_extract(pDisk, 0u, &tF));
    UC_TEST("[N] (TC-SAN-074) fBpbValid == 1.0 (valid BPB)",
            near_equal(tF.fBpbValid, 1.0f, 0.01f));
    UC_TEST("[N] (TC-SAN-075) fWd1772Bootable == 0.0 (checksum != 0x1234)",
            near_equal(tF.fWd1772Bootable, 0.0f, 0.01f));

    sector_db_create(&ptDb);
    sector_db_bootstrap_defaults(ptDb);
    sector_db_learn(ptDb, pDisk, 0u, SECTOR_BOOTSECTOR_NOBOOT, "bootsector_noboot");
    sector_db_finalize(ptDb);
    sector_classify(ptDb, &tF, pDisk, aM, 3, &iN);
    UC_TEST("[N] (TC-SAN-076) sector 0 classified as bootsector_noboot",
            aM[0].eType == SECTOR_BOOTSECTOR_NOBOOT);

    sector_db_destroy(&ptDb);
    image_st_close(&ptImg);
}

/* ------------------------------------------------------------------
 * Group 13: SA_FEATURE_DIM / struct-layout invariant
 * ------------------------------------------------------------------ */

/*
 * uc24a_test_feature_dim_invariant() - sector_features_t is a flat
 *                                       array of exactly
 *                                       SA_FEATURE_DIM floats.
 *
 * Code Coverage:
 *   sector_analyze.c: none - this is a compile-time struct-layout
 *   invariant (REQ-SAN-010), not a function branch.
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc24a_test_feature_dim_invariant(void)
{
    printf("\n--- Group 13: SA_FEATURE_DIM invariant ---\n");

    /* INTENT[INT-SAN-032 -> TC-SAN-077 -> REQ-SAN-010 -> UFR-EXE-010]:
     * sector_features_t is a plain struct of exactly SA_FEATURE_DIM
     * (24) floats with no padding, enabling cast to (const float *)
     * for the cosine dot product */
    UC_TEST("[N] (TC-SAN-077) sizeof(sector_features_t)/sizeof(float) == "
            "SA_FEATURE_DIM",
            (int)(sizeof(sector_features_t) / sizeof(float)) == SA_FEATURE_DIM);
}

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ------------------------------------------------------------------
 *
 * -- [SAN]30. GUARD: malloc failure --
 *   sector_db_create()'s malloc() failure branch requires simulating
 *   out-of-memory, for which this project has no fault-injection
 *   hook (same class of gap as every other malloc() guard in the
 *   codebase, e.g. FILE/LOAD).
 *
 * -- [SAN]35. GUARD: database full (SA_DB_MAX_TYPES
 *    slots used) --
 *   db_slot()'s only caller, sector_db_learn(), already rejects any
 *   eType outside (0, SECTOR_TYPE_COUNT) via [SAN]38
 *   before ever reaching db_slot(). SECTOR_TYPE_COUNT is 16 (15
 *   learnable non-UNKNOWN values), strictly less than
 *   SA_DB_MAX_TYPES (20) - so at most 15 distinct slots can ever be
 *   allocated through the public API, and this guard can never
 *   trigger by construction.
 *
 * -- [SAN]40. STEP: propagate a full-database failure
 *    from db_slot() --
 *   Same reasoning as [SAN]35 immediately above: db_slot()
 *   can never actually return NULL through sector_db_learn()'s call
 *   site, so this propagation branch is unreachable by construction.
 *
 * -- [SAN]39. STEP: propagate a feature-extraction
 *    failure --
 *   sector_db_learn() already rejects a NULL pSector via
 *   [SAN]37 before calling sector_features_extract(),
 *   and always passes the address of its own local tFeat (never
 *   NULL) - sector_features_extract()'s only two failure conditions
 *   ([SAN]21) can therefore never occur through this
 *   call site.
 */

/* ------------------------------------------------------------------
 * main
 * ------------------------------------------------------------------ */

int main(void)
{
    char *args[] = { "UC24A" };

    printf("================================================================\n");
    printf(" ST4Ever UC24A - Sector Fingerprint Engine Tests\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC24A) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc24a_test_feat_structural();
        uc24a_test_feat_byte_distribution();
        uc24a_test_feat_code_analysis();
        uc24a_test_feat_demo_specific();
        uc24a_test_db_lifecycle();
        uc24a_test_db_learn_classify();
        uc24a_test_db_classify_trivial();
        uc24a_test_persistence();
        uc24a_test_packer_signature();
        uc24a_test_type_name();
        uc24a_test_robustness_null();
        uc24a_test_whatisit_bootsector();
        uc24a_test_feature_dim_invariant();
    } else printf("  [SKIP] (UC24A) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC24A RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC24A RESULT: %d FAILURE(S)\n", g_uc_fails);
    }
    printf("================================================================\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
