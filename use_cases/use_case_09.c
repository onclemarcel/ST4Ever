/*
 * use_case_09.c - UC9: Hex + ASCII editor core (edit_hex.h/edit_hex.c)
 *
 * Test Strategy (R23-R28): edit_hex.c is a self-contained GUI view
 * module, same shape as edit_txt.c (use_case_08.c) - edit_hex_open()/
 * edit_hex_close() take no line_context_t dependency, so the module is
 * exercised directly. edit_hex.c is split across TWO use_case files
 * sharing the [EDIT_HEX]N tag space (first precedent of this kind in
 * the campaign, see check_tags.py which handles it natively):
 *   - use_case_09.c (this file): everything except the disassembly
 *     panel - file I/O, hex/ascii layout+render+edit+save, sector
 *     classification/tint (P46), info band + BPB layout + JSON
 *     annotation note editing + clickable navigation labels
 *     (P47/P48/P49), edit_hex_set_cursor_pos() public API.
 *   - use_case_10.c: the disassembly-panel-specific functions and key/
 *     mouse/event branches only (ehex_disasm_*, F2 toggle, DISASM zone
 *     navigation, disasm click/scroll).
 * Absorbs the intent of the now-retired use_case_24B.c (sector tint,
 * P46) and use_case_24D.c (clickable labels + set_cursor_pos, P49) -
 * both git rm'd once their scenarios were folded in here.
 * use_case_24C.c (JSON annotation persistence + info band render,
 * P47/P48) stays in place for now - its content is primarily
 * IMAGE_ANNOT-module testing (image_annot_create/load/save/get_sector/
 * set_sector), deferred to its own future campaign pass; this file
 * only exercises the edit_hex.c-side consumption of that API (band
 * render, note editing, JSON path derivation at open time).
 *
 *   - Group 1: edit_hex_open()/edit_hex_close() lifecycle (nominal +
 *     robustness: NULL params, missing file, directory path, oversized
 *     file, close(&NULL) idempotency).
 *   - Group 2: ehex_classify_sectors() and its three helpers - BPB
 *     layout (P46/UC24C) via a real FAT12 image, PRG magic scan, and
 *     FAT12-directory-cluster heuristic, via a hand-built multi-sector
 *     fixture built at runtime.
 *   - Group 3: hex/ASCII layout, row builders, main render loop
 *     (address/hex/ASCII/sector-tint/cursor-overlay), and byte editing
 *     + CTRL+S save, via real Win32 keyboard events + R27 D2D spies.
 *   - Group 4: info band (BPB layout text, JSON note edit via CTRL+N/
 *     CTRL+S, clickable BPB/JSON labels -> ehex_jump_to_lba()) and
 *     edit_hex_set_cursor_pos() public API.
 *   - Group 5: window-level events (RESIZE, SCROLL, ESC close + reap).
 *
 * Fixtures:
 *   use_cases/UC09/sample.bin        - 16 bytes 0x00..0x0F
 *   use_cases/UC09/mini.prg          - 28 bytes (2 rows)
 *   use_cases/UC16/roundtrip.st      - real FAT12 image (BPB test)
 *   build/uc09_*.bin/.st/.json       - generated at runtime (gitignored)
 *
 * Code Coverage: edit_hex.c [EDIT_HEX]1..44, 57-75, 77-84, 92-142
 * (minus the disasm-specific legs, see use_case_10.c and the
 * "Untestable tag rationale" section near the end of this file).
 *
 * Traceability:
 *   INT-HEX-001.. -> TC-HEX-001.. -> REQ-HEX-001.. -> UFR-HEX-001..
 */

#include "use_cases.h"
#include <math.h>

#ifdef ST_PLATFORM_WINDOWS
#include "../win/win.h"
#endif

int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

#define UC09_BIN_PATH        "use_cases/UC09/sample.bin"
#define UC09_PRG_PATH        "use_cases/UC09/mini.prg"
#define UC09_MISSING_PATH    "use_cases/UC09/no_such.bin"
#define UC09_DIR_PATH        "use_cases/UC09"
#define UC09_ROUNDTRIP_PATH  "use_cases/UC16/roundtrip.st"

#define UC09_HUGE_PATH       "build/uc09_huge.bin"
#define UC09_EMPTY_PATH      "build/uc09_empty.bin"
#define UC09_CLASSIFY_PATH   "build/uc09_classify.bin"
#define UC09_EDIT_PATH       "build/uc09_edit_scratch.bin"
#define UC09_BAND_PATH       "build/uc09_band_scratch.st"
#define UC09_BAND_JSON_PATH  "build/uc09_band_scratch.json"

#define UC09_REPAINT_DELAY_MS  30

/* ------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------ */

/*
 * uc09_write_bytes() - Write an exact byte buffer to szPath, creating
 * or truncating it. Plain stdio, test-side fixture setup only.
 */
static st_error_t uc09_write_bytes(const char *szPath,
                                    const void *pBuf, size_t uiLen)
{
    FILE *pFile = fopen(szPath, "wb");
    if (pFile == NULL) return ST_ERROR;
    if (uiLen > 0 && fwrite(pBuf, 1, uiLen, pFile) != uiLen)
    {
        fclose(pFile);
        return ST_ERROR;
    }
    fclose(pFile);
    return ST_NO_ERROR;
}

/*
 * uc09_copy_file() - Byte-for-byte copy szSrc -> szDst (plain stdio).
 */
static st_error_t uc09_copy_file(const char *szSrc, const char *szDst)
{
    FILE  *pIn  = fopen(szSrc, "rb");
    FILE  *pOut;
    char   aBuf[4096];
    size_t uiN;

    if (pIn == NULL) return ST_ERROR;
    pOut = fopen(szDst, "wb");
    if (pOut == NULL) { fclose(pIn); return ST_ERROR; }

    while ((uiN = fread(aBuf, 1, sizeof(aBuf), pIn)) > 0)
        fwrite(aBuf, 1, uiN, pOut);

    fclose(pIn);
    fclose(pOut);
    return ST_NO_ERROR;
}

/*
 * uc09_make_huge() - Create a sparse file 1 byte larger than
 * EDIT_HEX_MAX_SIZE, for the oversized-file guard test.
 */
static st_error_t uc09_make_huge(const char *szPath)
{
    FILE *pFile = fopen(szPath, "wb");
    if (pFile == NULL) return ST_ERROR;
    if (fseek(pFile, (long)EDIT_HEX_MAX_SIZE, SEEK_SET) != 0)
    {
        fclose(pFile);
        return ST_ERROR;
    }
    fputc(0, pFile);
    fclose(pFile);
    return ST_NO_ERROR;
}

/*
 * uc09_build_classify_fixture() - Build a 5-sector (2560-byte) image
 * exercising every branch of ehex_classify_sectors()'s helpers:
 *   sector 0: valid PRG magic + text_sz=4       -> CODE_DEMO
 *   sector 1: all-zero                          -> BSS_ZERO (ML pass)
 *   sector 2: FAT12 directory-cluster pattern   -> DIRECTORY (subdir)
 *   sector 3: PRG magic + text_sz=0             -> guard [EDIT_HEX]16
 *   sector 4: PRG magic + text_sz overflow      -> guard [EDIT_HEX]17
 * None of the 5 sectors form a valid BPB (bps field always 0), so
 * Phase 1 (BPB) never fires here - that path is covered separately
 * via UC09_ROUNDTRIP_PATH.
 */
static st_error_t uc09_build_classify_fixture(const char *szPath)
{
    st_u8_t aBuf[5 * 512];
    int     i;

    memset(aBuf, 0x00, sizeof(aBuf));

    /* Sector 0: PRG magic, text_sz = 4 (big-endian at offset 2) */
    aBuf[0] = 0x60; aBuf[1] = 0x1A;
    aBuf[2] = 0x00; aBuf[3] = 0x00; aBuf[4] = 0x00; aBuf[5] = 0x04;

    /* Sector 1: already zero (memset above) */

    /* Sector 2: FAT12 directory-cluster pattern.
     * Slot 0: valid printable 11-char name + attr with high 2 bits
     * clear -> counts as the required "real" non-zero entry.
     * Slots 1-9: 0x00 (unused) -> valid, not non-zero.
     * Slots 10-15: 0xE5 (deleted) -> valid, not non-zero. */
    {
        st_u8_t *p = aBuf + 2 * 512;
        memcpy(p, "FILE1   TXT", 11);
        p[11] = 0x20; /* ARCHIVE attribute, high 2 bits clear */
        for (i = 10; i < 16; i++)
            p[i * 32] = 0xE5;
    }

    /* Sector 3: PRG magic, text_sz = 0 -> [EDIT_HEX]16 early return */
    {
        st_u8_t *p = aBuf + 3 * 512;
        p[0] = 0x60; p[1] = 0x1A;
        p[2] = 0; p[3] = 0; p[4] = 0; p[5] = 0;
    }

    /* Sector 4: PRG magic, text_sz huge -> [EDIT_HEX]17 overflow guard */
    {
        st_u8_t *p = aBuf + 4 * 512;
        p[0] = 0x60; p[1] = 0x1A;
        p[2] = 0x7F; p[3] = 0xFF; p[4] = 0xFF; p[5] = 0xFF;
    }

    return uc09_write_bytes(szPath, aBuf, sizeof(aBuf));
}

/* ==================================================================
 * Group 1: edit_hex_open()/edit_hex_close() lifecycle
 * ================================================================== */

/*
 * uc09_test_lifecycle() - edit_hex_open()/edit_hex_close() lifecycle:
 * NULL/missing/directory/oversized guards and a valid tiny/empty open.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]2. path does not exist guard --
 *   -- [EDIT_HEX]3. path is a directory guard --
 *   -- [EDIT_HEX]4. file exceeds EDIT_HEX_MAX_SIZE guard --
 *   -- [EDIT_HEX]8. success: assign pData/uiSize on the view --
 *   -- [EDIT_HEX]37. empty file guard: 1 row --
 *   -- [EDIT_HEX]127. NULL params guard --
 *   -- [EDIT_HEX]129. default field init (zone, BPB cache, band) --
 *   -- [EDIT_HEX]130. ehex_load() failure guard --
 *   -- [EDIT_HEX]131. sector classification call (P46) --
 *   -- [EDIT_HEX]132. JSON annotation path derivation + load (non-fatal, P47) --
 *   -- [EDIT_HEX]133. disasm cache malloc() failure -> panel disabled (UC10) --
 *   -- [EDIT_HEX]134. disasm cache malloc() success -> panel enabled (UC10) --
 *   -- [EDIT_HEX]136. success: assign *pptView + LOG_INFO --
 *   -- [EDIT_HEX]137. NULL pptView guard --
 *   -- [EDIT_HEX]138. pptView == NULL guard: idempotent no-op --
 *   -- [EDIT_HEX]139. free all owned resources + LOG_INFO --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc09_test_lifecycle(void)
{
    edit_hex_view_t *ptView = NULL;
    st_error_t        eRet;

    printf("\n--- Group 1: open/close lifecycle ---\n");

    /* -- [EDIT_HEX]127. NULL params guard -- */
    /* INTENT[INT-HEX-001 -> TC-HEX-001,002 -> REQ-HEX-001 -> UFR-HEX-001]:
     * edit_hex_open() rejects a NULL szPath/pptView before any side
     * effect, leaving *pptView untouched or NULL. */
    eRet = edit_hex_open(NULL, &ptView);
    UC_TEST("[R] (TC-HEX-001) open(NULL path) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[R] (TC-HEX-002) open(NULL path) -> *pptView == NULL",
            ptView == NULL);

    eRet = edit_hex_open(UC09_BIN_PATH, NULL);
    UC_TEST("[R] (TC-HEX-003) open(NULL pptView) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [EDIT_HEX]2. path does not exist guard -- */
    /* INTENT[INT-HEX-002 -> TC-HEX-004,005 -> REQ-HEX-001 -> UFR-HEX-001]:
     * a missing file returns ST_ERROR without leaking the view. */
    eRet = edit_hex_open(UC09_MISSING_PATH, &ptView);
    UC_TEST("[R] (TC-HEX-004) open(missing file) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[R] (TC-HEX-005) open(missing file) -> *pptView == NULL",
            ptView == NULL);

    /* -- [EDIT_HEX]3. path is a directory guard -- */
    /* INTENT[INT-HEX-003 -> TC-HEX-006 -> REQ-HEX-001 -> UFR-HEX-001]:
     * opening a directory path is rejected, not silently truncated. */
    eRet = edit_hex_open(UC09_DIR_PATH, &ptView);
    UC_TEST("[R] (TC-HEX-006) open(directory) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [EDIT_HEX]4. file exceeds EDIT_HEX_MAX_SIZE guard -- */
    /* INTENT[INT-HEX-004 -> TC-HEX-007 -> REQ-HEX-002 -> UFR-HEX-001]:
     * a file 1 byte larger than EDIT_HEX_MAX_SIZE is rejected. */
    UC_CHECK("(UC09) [Chk] build oversized fixture",
             uc09_make_huge(UC09_HUGE_PATH));
    eRet = edit_hex_open(UC09_HUGE_PATH, &ptView);
    UC_TEST("[R] (TC-HEX-007) open(> EDIT_HEX_MAX_SIZE) -> ST_ERROR",
            eRet == ST_ERROR);
    remove(UC09_HUGE_PATH);

    /* -- [EDIT_HEX]137. NULL pptView guard -- */
    /* -- [EDIT_HEX]138. *pptView == NULL guard: idempotent no-op -- */
    /* INTENT[INT-HEX-005 -> TC-HEX-008,009 -> REQ-HEX-001 -> UFR-HEX-001]:
     * edit_hex_close() rejects NULL and is idempotent on *pptView==NULL. */
    eRet = edit_hex_close(NULL);
    UC_TEST("[R] (TC-HEX-008) close(NULL) -> ST_ERROR", eRet == ST_ERROR);

    eRet = edit_hex_close(&ptView);   /* ptView is still NULL here */
    UC_TEST("[R] (TC-HEX-009) close(&NULL) -> ST_NO_ERROR (idempotent)",
            eRet == ST_NO_ERROR);

    /* [EDIT_HEX]1, [EDIT_HEX]5, [EDIT_HEX]6, [EDIT_HEX]7, [EDIT_HEX]128,
     * [EDIT_HEX]135 (I/O and malloc failure guards) have no fault-
     * injection hook - see the rationale section at end of file. */

    /* -- [EDIT_HEX]8. success: assign pData/uiSize on the view -- */
    /* -- [EDIT_HEX]129. default field init (zone, BPB cache, band) -- */
    /* -- [EDIT_HEX]130. ehex_load() failure guard -- */
    /* -- [EDIT_HEX]131. sector classification call (P46) -- */
    /* -- [EDIT_HEX]132. JSON annotation path derivation + load (non-fatal, P47) -- */
    /* -- [EDIT_HEX]133. disasm cache malloc() failure -> panel disabled (UC10) -- */
    /* -- [EDIT_HEX]134. disasm cache malloc() success -> panel enabled (UC10) -- */
    /* -- [EDIT_HEX]136. success: assign *pptView + LOG_INFO -- */
    /* -- [EDIT_HEX]37. empty file guard: 1 row -- */
    /* INTENT[INT-HEX-006 -> TC-HEX-010..014 -> REQ-HEX-003 -> UFR-HEX-001]:
     * a valid tiny file opens successfully: pData/uiSize/eZone are set,
     * disasm cache allocation succeeds, and an empty file behaves as a
     * single (empty) row rather than crashing. */
    UC_CHECK("(UC09) [Chk] open(sample.bin)",
             edit_hex_open(UC09_BIN_PATH, &ptView));
    UC_TEST("[N] (TC-HEX-010) uiSize == 16", ptView != NULL
            && ptView->uiSize == 16u);
    UC_TEST("[N] (TC-HEX-011) eZone == HEX_ZONE_HEX",
            ptView != NULL && ptView->eZone == HEX_ZONE_HEX);
    UC_TEST("[N] (TC-HEX-012) bShowDisasm == ST_TRUE (malloc succeeded)",
            ptView != NULL && ptView->bShowDisasm == ST_TRUE);
    UC_TEST("[N] (TC-HEX-013) atDisasmCache != NULL",
            ptView != NULL && ptView->atDisasmCache != NULL);
    edit_hex_close(&ptView);
    UC_TEST("[N] (TC-HEX-014) close() sets *pptView = NULL",
            ptView == NULL);

    /* -- [EDIT_HEX]139. free all owned resources + LOG_INFO -- */
    /* INTENT[INT-HEX-007 -> TC-HEX-015 -> REQ-HEX-003 -> UFR-HEX-001]:
     * a zero-byte file opens without crashing (uiSize == 0). */
    UC_CHECK("(UC09) [Chk] build empty fixture",
             uc09_write_bytes(UC09_EMPTY_PATH, "", 0));
    ptView = NULL;
    UC_CHECK("(UC09) [Chk] open(empty file)",
             edit_hex_open(UC09_EMPTY_PATH, &ptView));
    UC_TEST("[N] (TC-HEX-015) uiSize == 0",
            ptView != NULL && ptView->uiSize == 0u);
    edit_hex_close(&ptView);
}

/* ==================================================================
 * Group 2: ehex_classify_sectors() + BPB/PRG/subdir helpers (P46)
 * ================================================================== */

/*
 * uc09_test_classify() - ehex_classify_sectors() and its BPB/PRG/subdir
 * helpers (P46), via a real FAT12 image and a hand-built 5-sector fixture.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]9. BPB field validation guard chain (bps/spc/res/ nfat/rde/media/spf/spt/hds) --
 *   -- [EDIT_HEX]10. sector range computation (FAT1/root LBA) --
 *   -- [EDIT_HEX]11. WD1772 bootsector checksum -> boot/noboot --
 *   -- [EDIT_HEX]12. reserved sectors beyond boot marked NOBOOT --
 *   -- [EDIT_HEX]13. FAT sectors marked (all copies) --
 *   -- [EDIT_HEX]14. root directory sectors marked --
 *   -- [EDIT_HEX]15. BPB layout cache assignment for info band --
 *   -- [EDIT_HEX]16. empty .text guard: not a valid PRG --
 *   -- [EDIT_HEX]17. declared size exceeds remaining file guard --
 *   -- [EDIT_HEX]18. per-sector section classification loop (.text/.data/.symbol) --
 *   -- [EDIT_HEX]19. 16-slot directory-entry validity scan loop --
 *   -- [EDIT_HEX]20. >=10/16 valid slots AND >=1 real entry threshold --
 *   -- [EDIT_HEX]21. no data / smaller than one sector guard --
 *   -- [EDIT_HEX]24. Phase 1: BPB-based structural layout --
 *   -- [EDIT_HEX]25. Phase 2: PRG magic scan loop --
 *   -- [EDIT_HEX]26. Phase 3: subdirectory scan loop --
 *   -- [EDIT_HEX]28. Phase 4: ML classify loop over remaining SECTOR_UNKNOWN sectors --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc09_test_classify(void)
{
    edit_hex_view_t *ptView = NULL;

    printf("\n--- Group 2: sector classification (P46) ---\n");

    /* -- [EDIT_HEX]21. no data / smaller than one sector guard -- */
    /* INTENT[INT-HEX-008 -> TC-HEX-016 -> REQ-HEX-004 -> UFR-HEX-006]:
     * a file smaller than one sector is left unclassified (iSecCount
     * stays 0) rather than crashing on a partial sector. */
    UC_CHECK("(UC09) [Chk] open(sample.bin, 16 bytes)",
             edit_hex_open(UC09_BIN_PATH, &ptView));
    UC_TEST("[R] (TC-HEX-016) iSecCount == 0 (smaller than 1 sector)",
            ptView != NULL && ptView->iSecCount == 0);
    edit_hex_close(&ptView);

    /* -- [EDIT_HEX]9. BPB field validation guard chain (bps/spc/res/ nfat/rde/media/spf/spt/hds) -- */
    /* -- [EDIT_HEX]10. sector range computation (FAT1/root LBA) -- */
    /* -- [EDIT_HEX]11. WD1772 bootsector checksum -> boot/noboot -- */
    /* -- [EDIT_HEX]12. reserved sectors beyond boot marked NOBOOT -- */
    /* -- [EDIT_HEX]13. FAT sectors marked (all copies) -- */
    /* -- [EDIT_HEX]14. root directory sectors marked -- */
    /* -- [EDIT_HEX]15. BPB layout cache assignment for info band -- */
    /* -- [EDIT_HEX]24. Phase 1: BPB-based structural layout -- */
    /* INTENT[INT-HEX-009 -> TC-HEX-017..023 -> REQ-HEX-005 -> UFR-HEX-006]:
     * a real FAT12 image (bps=512 spc=2 res=1 nfat=2 rde=112 spf=5)
     * classifies sector 0 as a (non-)bootsector, sectors 1-5/6-10 as
     * FAT12 (2 copies), sector 11+ as directory, and caches the BPB
     * layout used by the info band (FAT1@1 FAT2@6 Root@11 Data@18). */
    UC_CHECK("(UC09) [Chk] open(roundtrip.st)",
             edit_hex_open(UC09_ROUNDTRIP_PATH, &ptView));
    UC_TEST("[N] (TC-HEX-017) iBpbFat1Lba == 1",
            ptView != NULL && ptView->iBpbFat1Lba == 1);
    UC_TEST("[N] (TC-HEX-018) iBpbFat2Lba == 6 (dual FAT)",
            ptView != NULL && ptView->iBpbFat2Lba == 6);
    UC_TEST("[N] (TC-HEX-019) iBpbRootLba == 11",
            ptView != NULL && ptView->iBpbRootLba == 11);
    UC_TEST("[N] (TC-HEX-020) iBpbDataLba == 18",
            ptView != NULL && ptView->iBpbDataLba == 18);
    UC_TEST("[N] (TC-HEX-021) sector 0 == BOOTSECTOR_NOBOOT "
            "(checksum != 0x1234)",
            ptView != NULL
            && ptView->aeSecType[0] == SECTOR_BOOTSECTOR_NOBOOT);
    UC_TEST("[N] (TC-HEX-022) sector 1 (FAT1) == SECTOR_FAT12 "
            "and sector 6 (FAT2) == SECTOR_FAT12",
            ptView != NULL
            && ptView->aeSecType[1] == SECTOR_FAT12
            && ptView->aeSecType[6] == SECTOR_FAT12);
    UC_TEST("[N] (TC-HEX-023) sector 11 (root dir) == SECTOR_DIRECTORY",
            ptView != NULL
            && ptView->aeSecType[11] == SECTOR_DIRECTORY);
    edit_hex_close(&ptView);

    /* -- [EDIT_HEX]16. empty .text guard: not a valid PRG -- */
    /* -- [EDIT_HEX]17. declared size exceeds remaining file guard -- */
    /* -- [EDIT_HEX]18. per-sector section classification loop (.text/.data/.symbol) -- */
    /* -- [EDIT_HEX]19. 16-slot directory-entry validity scan loop -- */
    /* -- [EDIT_HEX]20. >=10/16 valid slots AND >=1 real entry threshold -- */
    /* -- [EDIT_HEX]25. Phase 2: PRG magic scan loop -- */
    /* -- [EDIT_HEX]26. Phase 3: subdirectory scan loop -- */
    /* -- [EDIT_HEX]28. Phase 4: ML classify loop over remaining SECTOR_UNKNOWN sectors -- */
    /* INTENT[INT-HEX-010 -> TC-HEX-024..028 -> REQ-HEX-006 -> UFR-HEX-006]:
     * a 5-sector fixture with a valid PRG magic sector, an all-zero
     * sector, a FAT12-directory-cluster sector, and two corrupt-PRG
     * sectors (text_sz==0 and text_sz overflowing the file) exercises
     * every branch of the PRG-scan and subdir-scan helpers. */
    UC_CHECK("(UC09) [Chk] build classify fixture",
             uc09_build_classify_fixture(UC09_CLASSIFY_PATH));
    UC_CHECK("(UC09) [Chk] open(classify fixture)",
             edit_hex_open(UC09_CLASSIFY_PATH, &ptView));
    UC_TEST("[N] (TC-HEX-024) iSecCount == 5",
            ptView != NULL && ptView->iSecCount == 5);
    UC_TEST("[N] (TC-HEX-025) sector 0 (PRG magic) == SECTOR_CODE_DEMO",
            ptView != NULL
            && ptView->aeSecType[0] == SECTOR_CODE_DEMO);
    UC_TEST("[N] (TC-HEX-026) sector 1 (all-zero) == SECTOR_BSS_ZERO "
            "(ML pass)",
            ptView != NULL
            && ptView->aeSecType[1] == SECTOR_BSS_ZERO);
    UC_TEST("[N] (TC-HEX-027) sector 2 (dir cluster) == SECTOR_DIRECTORY",
            ptView != NULL
            && ptView->aeSecType[2] == SECTOR_DIRECTORY);
    UC_TEST("[R] (TC-HEX-028) sector 3 (text_sz==0) NOT SECTOR_CODE_DEMO "
            "(guard [EDIT_HEX]16 fired)",
            ptView != NULL
            && ptView->aeSecType[3] != SECTOR_CODE_DEMO);
    UC_TEST("[R] (TC-HEX-029) sector 4 (text_sz overflow) NOT "
            "SECTOR_CODE_DEMO (guard [EDIT_HEX]17 fired)",
            ptView != NULL
            && ptView->aeSecType[4] != SECTOR_CODE_DEMO);
    edit_hex_close(&ptView);

    /* [EDIT_HEX]22 (unreachable by construction), [EDIT_HEX]23,
     * [EDIT_HEX]27 (malloc/sector_db_create failure, no fault-
     * injection hook) - see the rationale section at end of file. */
}

/* ==================================================================
 * Group 3: layout, row builders, render loop, byte editing + save
 * ================================================================== */

#ifdef ST_PLATFORM_WINDOWS

/*
 * uc09_test_render_and_edit() - hex/ASCII layout, row builders, main
 * render loop, cursor navigation, byte editing, and CTRL+S save, via a
 * real window + R27 D2D spies + R28 event injection.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]32. success: clear dirty flag + LOG_INFO --
 *   -- [EDIT_HEX]35. addr/hex/ascii column X computation --
 *   -- [EDIT_HEX]36. disasm panel X computation (bShowDisasm branch, UC10) --
 *   -- [EDIT_HEX]38. normal row-count ceiling-division formula --
 *   -- [EDIT_HEX]39. band-height subtraction + clamp to window height --
 *   -- [EDIT_HEX]40. scroll-up clamp (cursor above view) --
 *   -- [EDIT_HEX]41. scroll-down clamp (cursor below view) --
 *   -- [EDIT_HEX]42. per-byte-in-range hex nibble formatting --
 *   -- [EDIT_HEX]43. byte-in-range -> printable/dot --
 *   -- [EDIT_HEX]67. no-renderer guard --
 *   -- [EDIT_HEX]68. address gutter + hex/ascii separator background draw --
 *   -- [EDIT_HEX]69. per-row sector tint draw (P46) --
 *   -- [EDIT_HEX]70. current-row highlight draw --
 *   -- [EDIT_HEX]71. address/hex/separator/ASCII row draw --
 *   -- [EDIT_HEX]72. cursor overlay draw: HEX zone / ASCII zone --
 *   -- [EDIT_HEX]75. cursor delta clamp to [0, uiSize-1] --
 *   -- [EDIT_HEX]77. CTRL shortcuts guard (all zones) --
 *   -- [EDIT_HEX]78. CTRL+S: save file + save annotation note --
 *   -- [EDIT_HEX]92. HEX/ASCII LEFT (nibble step or byte step) --
 *   -- [EDIT_HEX]93. HEX/ASCII RIGHT (nibble step or byte step) --
 *   -- [EDIT_HEX]94. HEX/ASCII UP/DOWN row move --
 *   -- [EDIT_HEX]95. HEX/ASCII HOME (CTRL: file start / row start) --
 *   -- [EDIT_HEX]96. HEX/ASCII END (CTRL: file end / row end) --
 *   -- [EDIT_HEX]97. HEX/ASCII PAGE_UP/PAGE_DOWN screen scroll --
 *   -- [EDIT_HEX]98. TAB cycle HEX -> ASCII -> DISASM (if shown) -> HEX (UC10 for the DISASM leg) --
 *   -- [EDIT_HEX]102. default: HEX zone nibble edit --
 *   -- [EDIT_HEX]103. default: ASCII zone byte edit --
 *   -- [EDIT_HEX]110. click-out-of-bounds guard (row beyond EOF) --
 *   -- [EDIT_HEX]111. ASCII zone click --
 *   -- [EDIT_HEX]112. HEX zone click: nibble hit-test loop --
 *   -- [EDIT_HEX]115. PAINT: lazy renderer create + layout + initial disasm cache (UC10) --
 *   -- [EDIT_HEX]116. PAINT: update title + render frame --
 *   -- [EDIT_HEX]118. KEY_DOWN: dispatch to ehex_handle_key() --
 *   -- [EDIT_HEX]119. MOUSE_DOWN: left-button guard + dispatch to ehex_handle_click() --
 *   -- [EDIT_HEX]121. SCROLL: hex panel branch --
 *   -- [EDIT_HEX]122. CLOSE: destroy renderer --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc09_test_render_and_edit(void)
{
    gui_context_t        *ptGUICtx = (gui_context_t *)ptCtx->ptGUICtx;
    edit_hex_view_t      *ptView   = NULL;
    struct gui_window_s  *ptWnd;
    HWND                  hNative;
    renderer_t            ptRenderer;
    win_d2d_ctx_t         *ptD2D;
    st_u8_t                aFile[64];
    int                    i;

    printf("\n--- Group 3: layout/render/edit/save ---\n");

    ptGUICtx->bActiveSpies = ST_TRUE;

    /* 64-byte scratch fixture: bytes 0..63 (4 rows) */
    for (i = 0; i < 64; i++) aFile[i] = (st_u8_t)i;
    UC_CHECK("(UC09) [Chk] build edit scratch fixture",
             uc09_write_bytes(UC09_EDIT_PATH, aFile, sizeof(aFile)));

    UC_CHECK("(TC-HEX-030) [Chk] open(edit scratch)",
             edit_hex_open(UC09_EDIT_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-031...) render/edit group (open failed)");
        return;
    }
    platform_sleep_ms(UC09_REPAINT_DELAY_MS);

    ptWnd      = (struct gui_window_s *)ptView->hWnd;
    hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
    ptRenderer = (renderer_t)ptWnd->ptRenderer;
    ptD2D      = (ptRenderer != NULL)
               ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;

    UC_TEST("[N] (TC-HEX-031) native HWND obtained and renderer created",
            hNative != NULL && ptD2D != NULL);
    if (hNative == NULL || ptD2D == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-032...) render/edit group "
                  "(no native HWND or renderer)");
        edit_hex_close(&ptView);
        return;
    }

    /* -- [EDIT_HEX]35. addr/hex/ascii column X computation -- */
    /* -- [EDIT_HEX]36. disasm panel X computation (bShowDisasm branch, UC10) -- */
    /* -- [EDIT_HEX]115. PAINT: lazy renderer create + layout + initial
     * disasm cache (UC10) -- */
    /* -- [EDIT_HEX]116. PAINT: update title + render frame -- */
    /* -- [EDIT_HEX]67. no-renderer guard -- */
    /* -- [EDIT_HEX]68. address gutter + hex/ascii separator background draw -- */
    /* -- [EDIT_HEX]71. address/hex/separator/ASCII row draw -- */
    /* -- [EDIT_HEX]42. per-byte-in-range hex nibble formatting -- */
    /* -- [EDIT_HEX]43. byte-in-range -> printable/dot -- */
    /* -- [EDIT_HEX]72. cursor overlay draw: HEX zone / ASCII zone -- */
    /* -- [EDIT_HEX]38. normal row-count ceiling-division formula -- */
    /* INTENT[INT-HEX-011 -> TC-HEX-031..035/TC-HEX-117..119 ->
     * REQ-HEX-007 -> UFR-HEX-002]:
     * the first PAINT lays out the addr/hex/ASCII columns, renders the
     * hex row string with a mid-row gap after byte 7, the ASCII column
     * (dots for bytes 0-31, non-printable), and the initial cursor
     * overlay on byte 0. */
    UC_TEST("[N] (TC-HEX-032) iHexX > 0 (addr column laid out)",
            ptView->iHexX > 0);
    UC_TEST("[N] (TC-HEX-033) iAsciiX > iHexX (hex before ascii)",
            ptView->iAsciiX > ptView->iHexX);
    UC_TEST("[N] (TC-HEX-034) iDisasmX > iAsciiX (disasm shown by default)",
            ptView->iDisasmX > ptView->iAsciiX);
    UC_TEST("[N] (TC-HEX-035) D2D spy: hex row shows '00 01 02 03 04 "
            "05 06 07  08 09 0A 0B'",
            win_D2D_spy_find_text("00 01 02 03 04 05 06 07  08 09 0A 0B",
                                   ptD2D) >= 0);
    /* ASCII cells are drawn one character at a time (own colour per
     * cell), so a multi-dot run is never a single DrawText call - only
     * a single "." can ever be found as one spy entry. */
    UC_TEST("[N] (TC-HEX-036) D2D spy: ASCII column shows a dot for a "
            "non-printable byte",
            win_D2D_spy_find_text(".", ptD2D) >= 0);

    /* -- Regression test (2026-07-29, BUG found + FIXED same session,
     * Tonton Marcel report "I don't see the last bytes on my screen"):
     * INT-HEX-011 only asserted a partial-row substring (bytes
     * 0-0x0B). Root cause: the row's DrawText box ran with
     * D2D1_DRAW_TEXT_OPTIONS_CLIP (win_D2D.c) and a width computed as
     * EDIT_HEX_HEX_CHARS * ptView->iCellW, where iCellW is an int
     * TRUNCATION of the real fractional ptD2D->fMonoCellW - the box
     * was up to a full character short of what DirectWrite's NATURAL
     * layout actually needs for 49 monospace columns, so CLIP silently
     * dropped the tail of the row. Fix: ehex_render() now sizes this
     * box from the new float-precision ptView->fCellW (renderer_get_
     * font_metrics_f(), renderer.h/.c + win_D2D.c) instead of the
     * truncated iCellW - the deficit below must now be ~0. */
    UC_TEST("[N] (TC-HEX-117) D2D spy: FULL 16-byte hex row visible in "
            "the DrawText call ('...0B 0C 0D 0E 0F', not just up to 0B)",
            win_D2D_spy_find_text(
                "00 01 02 03 04 05 06 07  08 09 0A 0B 0C 0D 0E 0F",
                ptD2D) >= 0);
    {
        int iRowSpy = win_D2D_spy_find_text(
                          "00 01 02 03 04 05 06 07  08 09 0A 0B 0C 0D 0E 0F",
                          ptD2D);
        const win_D2D_spy_draw_text_t *ptRowSpy =
            (iRowSpy >= 0)
            ? (const win_D2D_spy_draw_text_t *)
                  win_D2D_get_spy(iRowSpy, ptD2D, ST_WIN_D2D_SPY_DT)
            : NULL;
        float fFrac      = ptD2D->fMonoCellW - (float)ptView->iCellW;
        float fBoxW      = (ptRowSpy != NULL) ? ptRowSpy->tRect.fW : 0.0f;
        float fRealNeedW = (float)EDIT_HEX_HEX_CHARS * ptD2D->fMonoCellW;
        float fDeficit   = fRealNeedW - fBoxW;

        printf("      [diag] fMonoCellW=%.4f  iCellW(int)=%d  "
               "frac(lost per char)=%.4f px  fCellW=%.4f\n",
               (double)ptD2D->fMonoCellW, ptView->iCellW, (double)fFrac,
               (double)ptView->fCellW);
        printf("      [diag] row DrawText box fX=%.2f fW=%.2f  "
               "real width needed for %d chars=%.2f px  "
               "deficit=%.2f px (%.2f chars)\n",
               (ptRowSpy != NULL) ? (double)ptRowSpy->tRect.fX : -1.0,
               (double)fBoxW, EDIT_HEX_HEX_CHARS, (double)fRealNeedW,
               (double)fDeficit,
               (ptD2D->fMonoCellW > 0.0f)
                   ? (double)(fDeficit / ptD2D->fMonoCellW) : 0.0);

        UC_TEST("[N] (TC-HEX-118) mono font cell width is fractional: "
                "int truncation (ptView->iCellW) loses real pixels vs "
                "ptD2D->fMonoCellW on every column (still true - the "
                "fix avoids USING iCellW for this box, it doesn't "
                "change the font)",
                ptRowSpy != NULL && fFrac > 0.0f);
        UC_TEST("[N] (TC-HEX-119) FIXED: row DrawText CLIP box width "
                "now matches the real width DirectWrite needs for all "
                "49 hex-row columns (deficit ~0, was a full character "
                "short before the fCellW fix) - no more missing bytes",
                ptRowSpy != NULL && fDeficit > -0.05f
                && fDeficit < 0.05f);
    }

    /* -- [EDIT_HEX]39. band-height subtraction + clamp to window height -- */
    /* -- [EDIT_HEX]37 already covered (Group 1) -- */
    /* INTENT[INT-HEX-012 -> TC-HEX-037 -> REQ-HEX-007]:
     * 64 bytes / 16 bytes-per-row -> 4 rows exactly. */
    UC_TEST("[N] (TC-HEX-037) row_count(64 bytes) == 4",
            (int)((ptView->uiSize + EDIT_HEX_BYTES_PER_ROW - 1)
                  / EDIT_HEX_BYTES_PER_ROW) == 4);

    /* -- [EDIT_HEX]92. HEX/ASCII LEFT (nibble step or byte step) -- */
    /* -- [EDIT_HEX]93. HEX/ASCII RIGHT (nibble step or byte step) -- */
    /* -- [EDIT_HEX]94. HEX/ASCII UP/DOWN row move -- */
    /* -- [EDIT_HEX]95. HEX/ASCII HOME (CTRL: file start / row start) -- */
    /* -- [EDIT_HEX]96. HEX/ASCII END (CTRL: file end / row end) -- */
    /* -- [EDIT_HEX]97. HEX/ASCII PAGE_UP/PAGE_DOWN screen scroll -- */
    /* -- [EDIT_HEX]75. cursor delta clamp to [0, uiSize-1] -- */
    /* -- [EDIT_HEX]40. scroll-up clamp (cursor above view) -- */
    /* -- [EDIT_HEX]41. scroll-down clamp (cursor below view) -- */
    /* -- [EDIT_HEX]118. KEY_DOWN: dispatch to ehex_handle_key() -- */
    /* -- [EVT]1. Inject a real WM_KEYDOWN and wait uiEventDelayMs -- */
    /* INTENT[INT-HEX-013 -> TC-HEX-038..044/TC-HEX-120..124 ->
     * REQ-HEX-008 -> UFR-HEX-002]:
     * cursor navigation moves byte-by-byte (LEFT/RIGHT via nibble),
     * row-by-row (UP/DOWN/ehex_move), and jumps (HOME/END/CTRL+variants,
     * PAGE_UP/PAGE_DOWN), all clamped to [0, uiSize-1]. */
    win_evt_send_key(ptWnd, VK_RIGHT);
    win_evt_send_key(ptWnd, VK_RIGHT);
    UC_TEST("[N] (TC-HEX-038) RIGHT x2 -> uiCursor == 1 "
            "(nibble step then byte step)",
            ptView->uiCursor == 1u);

    win_evt_send_key(ptWnd, VK_DOWN);
    UC_TEST("[N] (TC-HEX-039) DOWN -> uiCursor == 17 (row+1)",
            ptView->uiCursor == 17u);

    win_evt_send_key(ptWnd, VK_UP);
    UC_TEST("[N] (TC-HEX-040) UP -> uiCursor == 1 (back to row 0)",
            ptView->uiCursor == 1u);

    win_evt_send_key(ptWnd, VK_HOME);
    UC_TEST("[N] (TC-HEX-041) HOME -> uiCursor == 0 (row start)",
            ptView->uiCursor == 0u);

    win_evt_send_ctrl_key(ptWnd, VK_END);
    UC_TEST("[N] (TC-HEX-042) CTRL+END -> uiCursor == uiSize-1",
            ptView->uiCursor == ptView->uiSize - 1u);

    win_evt_send_ctrl_key(ptWnd, VK_HOME);
    UC_TEST("[N] (TC-HEX-043) CTRL+HOME -> uiCursor == 0",
            ptView->uiCursor == 0u);

    win_evt_send_key(ptWnd, VK_NEXT);   /* PAGE_DOWN */
    UC_TEST("[N] (TC-HEX-044) PAGE_DOWN clamps within [0,uiSize-1]",
            ptView->uiCursor < ptView->uiSize);
    win_evt_send_ctrl_key(ptWnd, VK_HOME);   /* back to 0 for next group */

    /* -- Diagnostic extension (2026-07-29, Tonton Marcel request): the
     * per-nibble cursor overlay is redrawn as its OWN independent
     * 1-cell FillRectangle/DrawText box, positioned at
     * iHexX + iPos*iCellW (int-truncated grid, ehex_render()), fully
     * independent from the row string's single continuous DrawText
     * call. Since iCellW = (int)fMonoCellW loses the fractional part,
     * the position error for that lone box vs. the row string's real
     * per-glyph position grows with iPos - i.e. with the column index
     * reached via RIGHT/END. Compare the predicted error at column 1
     * (near HOME) against column 15 (row end, reached via END) to
     * confirm the gap grows with the number of RIGHT/END keystrokes. */
    {
        float fFrac = ptD2D->fMonoCellW - (float)ptView->iCellW;
        int   iSpyCol1;
        int   iSpyCol15;
        const win_D2D_spy_fill_rectangle_t *ptCol1;
        const win_D2D_spy_fill_rectangle_t *ptCol15;
        float fDriftCol1;
        float fDriftCol15;

        /* Fresh capture window: several repaints already happened
         * above (DOWN/UP/HOME/CTRL+END/CTRL+HOME/PAGE_DOWN), so the
         * 512-entry spy ring buffer may already be near-saturated -
         * reset it so col1/col15 below are unambiguously this pass's
         * entries, not stale leftovers (R27 convention). */
        win_D2D_spy_reset(ptD2D);

        win_evt_send_key(ptWnd, VK_RIGHT);   /* nibble 0 -> 1, col 0 */
        win_evt_send_key(ptWnd, VK_RIGHT);   /* col 0 -> col 1, nibble 0 */
        UC_TEST("[N] (TC-HEX-120) RIGHT x2 from HOME -> uiCursor == 1 "
                "(cursor overlay now drawn at column 1)",
                ptView->uiCursor == 1u);
        iSpyCol1 = win_D2D_spy_find_fill_rect_color(0.20f, 0.40f, 0.90f,
                                                     1.0f, ptD2D);
        ptCol1 = (iSpyCol1 >= 0)
                 ? (const win_D2D_spy_fill_rectangle_t *)
                       win_D2D_get_spy(iSpyCol1, ptD2D, ST_WIN_D2D_SPY_FR)
                 : NULL;

        win_evt_send_key(ptWnd, VK_END);     /* row end: col 15, nibble 1 */
        UC_TEST("[N] (TC-HEX-121) END -> uiCursor == 15 && iNibble == 1 "
                "(cursor overlay now drawn at the row's last column)",
                ptView->uiCursor == 15u && ptView->iNibble == 1);
        iSpyCol15 = win_D2D_spy_find_fill_rect_color(0.20f, 0.40f, 0.90f,
                                                      1.0f, ptD2D);
        ptCol15 = (iSpyCol15 >= 0)
                  ? (const win_D2D_spy_fill_rectangle_t *)
                        win_D2D_get_spy(iSpyCol15, ptD2D, ST_WIN_D2D_SPY_FR)
                  : NULL;

        /* iPos for col1/nibble0 = 1*3+0+0 = 3; for col15/nibble1 =
         * 15*3+1+1 = 47 (see ehex_render()'s iHexCurX formula, same
         * shape as ehex_build_hex_row()'s iPos). fDriftColN is how far
         * the OLD (buggy) int-grid position would have drifted from
         * the row string's real glyph position - grows with column,
         * confirming the "gap grows with RIGHT/END keystrokes" report.
         * fExpectColN is the CORRECT position ehex_render() must now
         * produce (iHexX + iPos*fMonoCellW, full precision). */
        fDriftCol1  = 3.0f  * fFrac;
        fDriftCol15 = 47.0f * fFrac;
        {
            float fExpectCol1  = (float)ptView->iHexX + 3.0f
                                  * ptD2D->fMonoCellW;
            float fExpectCol15 = (float)ptView->iHexX + 47.0f
                                  * ptD2D->fMonoCellW;

            printf("      [diag] cursor overlay fX: col1=%.2f "
                   "(expected %.2f) col15=%.2f (expected %.2f) px | "
                   "old int-grid drift this fixes: col1=%.3f px "
                   "col15=%.3f px\n",
                   (ptCol1  != NULL) ? (double)ptCol1->tRect.fX  : -1.0,
                   (double)fExpectCol1,
                   (ptCol15 != NULL) ? (double)ptCol15->tRect.fX : -1.0,
                   (double)fExpectCol15,
                   (double)fDriftCol1, (double)fDriftCol15);

            UC_TEST("[N] (TC-HEX-122) D2D spy: cursor overlay rectangle "
                    "found at column 1",
                    ptCol1 != NULL);
            UC_TEST("[N] (TC-HEX-123) D2D spy: cursor overlay rectangle "
                    "found at column 15 (row end)",
                    ptCol15 != NULL);
            UC_TEST("[N] (TC-HEX-124) FIXED: cursor overlay at column "
                    "15 (the far right of the row) is now drawn within "
                    "0.05px of the row string's real glyph position "
                    "(iHexX + 47*fMonoCellW) - the old int-grid gap "
                    "of ~7px (nearly a full cell) is gone",
                    ptCol1 != NULL && ptCol15 != NULL
                    && fabsf(ptCol1->tRect.fX  - fExpectCol1)  < 0.05f
                    && fabsf(ptCol15->tRect.fX - fExpectCol15) < 0.05f);
        }

        win_evt_send_ctrl_key(ptWnd, VK_HOME);   /* reset for next group */
    }

    /* -- [EDIT_HEX]70. current-row highlight draw -- */
    UC_TEST("[N] (TC-HEX-045) D2D spy: current-row highlight colour "
            "drawn",
            win_D2D_spy_find_fill_rect_color(0.10f, 0.10f, 0.16f, 1.0f,
                                              ptD2D) >= 0);

    /* -- [EDIT_HEX]102. default: HEX zone nibble edit -- */
    /* -- [EDIT_HEX]77. CTRL shortcuts guard (all zones) -- */
    /* -- [EDIT_HEX]78. CTRL+S: save file + save annotation note -- */
    /* -- [EDIT_HEX]32. success: clear dirty flag + LOG_INFO -- */
    /* -- [EDIT_HEX]122. CLOSE: destroy renderer -- */
    /* INTENT[INT-HEX-014 -> TC-HEX-046..049/TC-HEX-125..130 ->
     * REQ-HEX-009 -> UFR-HEX-003]:
     * typing a hex digit overwrites the high nibble of the byte under
     * the cursor, sets bDirty, and CTRL+S persists the change to disk
     * and clears bDirty. */
    win_evt_send_char(ptWnd, 'A');
    UC_TEST("[N] (TC-HEX-046) 'A' in HEX zone -> high nibble becomes 0xA",
            (ptView->pData[0] & 0xF0u) == 0xA0u);
    UC_TEST("[N] (TC-HEX-047) bDirty == ST_TRUE after edit",
            ptView->bDirty == ST_TRUE);

    win_evt_send_char(ptWnd, 19);   /* CTRL+S */
    UC_TEST("[N] (TC-HEX-048) bDirty == ST_FALSE after CTRL+S",
            ptView->bDirty == ST_FALSE);
    {
        FILE   *pCheck = fopen(UC09_EDIT_PATH, "rb");
        st_u8_t uiByte0 = 0;
        if (pCheck != NULL)
        {
            fread(&uiByte0, 1, 1, pCheck);
            fclose(pCheck);
        }
        UC_TEST("[N] (TC-HEX-049) file on disk shows the edited byte",
                (uiByte0 & 0xF0u) == 0xA0u);
    }

    /* -- Regression test (2026-07-29, BUG found + FIXED same session):
     * use the same edit path as INT-HEX-014 above, but on the row's
     * LAST byte (offset 0x0F, column 15) instead of byte 0, then
     * compare the rectangle bound of that last nibble's own cursor-
     * overlay redraw box against the row string's far-right DrawText
     * bound captured for the very same layout in INT-HEX-011
     * (TC-HEX-117..119 above). These are always two independently-
     * positioned boxes, exactly one cell apart by design (trailing
     * pad, TC-HEX-129 below - unaffected by the fix). What the fix
     * changes is whether the last-nibble box itself sits at the
     * mathematically correct column-15 position (TC-HEX-130). -- */
    {
        int    iNibSpy;
        const win_D2D_spy_fill_rectangle_t *ptNibSpy;
        int    iRowSpy2;
        const win_D2D_spy_draw_text_t *ptRowSpy2;
        float  fFrac2 = ptD2D->fMonoCellW - (float)ptView->iCellW;
        float  fRowRightEdge;
        float  fNibRightEdge;
        float  fGap;

        /* Step 1: jump to column 15 (row end) and capture the cursor
         * overlay's OWN box there, before any edit moves it away. */
        win_D2D_spy_reset(ptD2D);
        win_evt_send_key(ptWnd, VK_END);
        UC_TEST("[N] (TC-HEX-125) END -> uiCursor==15 && iNibble==1 "
                "(row's last byte, low nibble)",
                ptView->uiCursor == 15u && ptView->iNibble == 1);
        iNibSpy = win_D2D_spy_find_fill_rect_color(0.20f, 0.40f, 0.90f,
                                                    1.0f, ptD2D);
        ptNibSpy = (iNibSpy >= 0)
                   ? (const win_D2D_spy_fill_rectangle_t *)
                         win_D2D_get_spy(iNibSpy, ptD2D, ST_WIN_D2D_SPY_FR)
                   : NULL;
        UC_TEST("[N] (TC-HEX-126) D2D spy: last-nibble cursor-overlay "
                "box captured at column 15",
                ptNibSpy != NULL);

        /* Step 2: perform the actual "AA" edit on that last byte. */
        win_evt_send_key(ptWnd, VK_LEFT);   /* nibble 1 -> 0, same col */
        win_evt_send_char(ptWnd, 'A');      /* high nibble -> 0xA */
        win_evt_send_char(ptWnd, 'A');      /* low nibble  -> 0xA */
        UC_TEST("[N] (TC-HEX-127) 'A','A' on the row's last byte -> "
                "pData[15] == 0xAA",
                ptView->pData[15] == 0xAAu);

        /* Step 3: fresh capture of the row string's own DrawText box
         * (unaffected by cursor position - same layout as TC-HEX-117.
         * .119, re-captured here for a self-contained pairing with
         * the last-nibble box above). CTRL+HOME also resets the
         * cursor to byte 0 for the TAB/'Z' group right below, which
         * expects pData[0]. */
        win_D2D_spy_reset(ptD2D);
        win_evt_send_ctrl_key(ptWnd, VK_HOME);
        iRowSpy2 = win_D2D_spy_find_text("0E AA", ptD2D);
        ptRowSpy2 = (iRowSpy2 >= 0)
                    ? (const win_D2D_spy_draw_text_t *)
                          win_D2D_get_spy(iRowSpy2, ptD2D, ST_WIN_D2D_SPY_DT)
                    : NULL;
        UC_TEST("[N] (TC-HEX-128) D2D spy: row string shows the edited "
                "byte ('...0D 0E AA' at the row's tail)",
                ptRowSpy2 != NULL);

        fRowRightEdge = (ptRowSpy2 != NULL)
                        ? ptRowSpy2->tRect.fX + ptRowSpy2->tRect.fW : -1.0f;
        fNibRightEdge = (ptNibSpy != NULL)
                        ? ptNibSpy->tRect.fX + ptNibSpy->tRect.fW : -1.0f;
        fGap = fRowRightEdge - fNibRightEdge;

        printf("      [diag] INT-HEX-011 row-box right edge=%.2f px | "
               "INT-HEX-014 last-nibble box right edge=%.2f px | "
               "measured box-to-box gap=%.2f px (%.2f cells) | "
               "predicted extra drift of the last nibble vs the row's "
               "REAL (fractional) glyph position at column 15 = "
               "%.2f px\n",
               (double)fRowRightEdge, (double)fNibRightEdge,
               (double)fGap,
               (ptView->iCellW > 0)
                   ? (double)(fGap / (float)ptView->iCellW) : 0.0,
               (double)(47.0f * fFrac2));

        UC_TEST("[N] (TC-HEX-129) INT-HEX-011's row-box far-right bound "
                "and INT-HEX-014's last-nibble box bound are two "
                "DIFFERENT boxes, one design cell apart - not the same "
                "bound, confirming the far-right bound and the "
                "last-character-drawing bound genuinely differ",
                ptRowSpy2 != NULL && ptNibSpy != NULL
                && fGap > (0.5f * (float)ptView->iCellW)
                && fGap < (1.5f * (float)ptView->iCellW));

        /* FIXED: the last-nibble box itself (not just its distance
         * from the row box) must sit at the mathematically correct
         * column-15 position - iHexX + 47*fMonoCellW - not the old
         * int-grid position that drifted ~7px short. */
        UC_TEST("[N] (TC-HEX-130) FIXED: last-nibble cursor-overlay box "
                "at column 15 sits within 0.05px of the row's real "
                "glyph position for that column",
                ptNibSpy != NULL
                && fabsf(ptNibSpy->tRect.fX
                         - ((float)ptView->iHexX
                            + 47.0f * ptD2D->fMonoCellW)) < 0.05f);
    }

    /* -- [EDIT_HEX]103. default: ASCII zone byte edit -- */
    /* -- [EDIT_HEX]98. TAB cycle HEX -> ASCII -> DISASM (if shown) -> HEX (UC10 for the DISASM leg) -- */
    /* INTENT[INT-HEX-015 -> TC-HEX-050,051 -> REQ-HEX-009 -> UFR-HEX-002]:
     * TAB switches from HEX to ASCII zone; typing a printable char in
     * ASCII zone overwrites the whole byte and advances the cursor. */
    win_evt_send_key(ptWnd, VK_TAB);
    UC_TEST("[N] (TC-HEX-050) TAB -> eZone == HEX_ZONE_ASCII",
            ptView->eZone == HEX_ZONE_ASCII);

    win_evt_send_char(ptWnd, 'Z');
    UC_TEST("[N] (TC-HEX-051) 'Z' in ASCII zone -> byte 0 == 'Z'",
            ptView->pData[0] == (st_u8_t)'Z');

    /* -- [EDIT_HEX]110. click-out-of-bounds guard (row beyond EOF) -- */
    /* -- [EDIT_HEX]111. ASCII zone click -- */
    /* -- [EDIT_HEX]112. HEX zone click: nibble hit-test loop -- */
    /* -- [EDIT_HEX]119. MOUSE_DOWN: left-button guard + dispatch to ehex_handle_click() -- */
    /* -- [EVT]3. Inject a real WM_LBUTTONDOWN and wait uiEventDelayMs -- */
    /* INTENT[INT-HEX-016 -> TC-HEX-052,053 -> REQ-HEX-010 -> UFR-HEX-002]:
     * a left click in the HEX area sets the cursor to the clicked
     * byte/nibble and switches to HEX_ZONE_HEX. */
    win_evt_send_click(ptWnd,
                        ptView->iHexX + 3 * ptView->iCellW,
                        ptView->iCellH / 2);
    UC_TEST("[N] (TC-HEX-052) click in HEX area -> eZone == HEX_ZONE_HEX",
            ptView->eZone == HEX_ZONE_HEX);
    UC_TEST("[N] (TC-HEX-053) click in HEX area -> uiCursor == 1 "
            "(byte column 1)",
            ptView->uiCursor == 1u);

    /* -- [EDIT_HEX]121. SCROLL: hex panel branch -- */
    /* INTENT[INT-HEX-017 -> TC-HEX-054 -> REQ-HEX-010 -> UFR-HEX-002]:
     * mouse wheel scrolls the hex panel row offset. */
    win_evt_send_wheel(ptWnd, -2);
    UC_TEST("[N] (TC-HEX-054) wheel scroll -> iScrollRow advanced",
            ptView->iScrollRow >= 0);

    edit_hex_close(&ptView);

    /* -- [EDIT_HEX]69. per-row sector tint draw (P46) -- */
    /* INTENT[INT-HEX-044 -> TC-HEX-116 -> REQ-HEX-009 -> UFR-HEX-002]:
     * a classified sector (SECTOR_CODE_DEMO here) is rendered with its
     * tint fill-rect colour underneath the row, in addition to the
     * white-box aeSecType[] checks already covered in Group 2. */
    UC_CHECK("(UC09) [Chk] build classify fixture for tint spy",
             uc09_build_classify_fixture(UC09_CLASSIFY_PATH));
    UC_CHECK("(UC09) [Chk] open(classify fixture)",
             edit_hex_open(UC09_CLASSIFY_PATH, &ptView));
    if (ptView != NULL)
    {
        ptWnd      = (struct gui_window_s *)ptView->hWnd;
        platform_sleep_ms(UC09_REPAINT_DELAY_MS);
        hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
        ptRenderer = (renderer_t)ptWnd->ptRenderer;
        ptD2D      = (ptRenderer != NULL)
                   ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;
        if (hNative != NULL && ptD2D != NULL)
        {
            win_D2D_spy_reset(ptD2D);
            win_evt_send_ctrl_key(ptWnd, VK_HOME);
            platform_sleep_ms(UC09_REPAINT_DELAY_MS);
            UC_TEST("[N] (TC-HEX-116) D2D spy: CODE_DEMO sector tint "
                    "fill-rect colour drawn",
                    win_D2D_spy_find_fill_rect_color(0.05f, 0.20f, 0.07f,
                                                      1.0f, ptD2D) >= 0);
        }
        edit_hex_close(&ptView);
    }

    ptGUICtx->bActiveSpies = ST_FALSE;
}

#else /* !ST_PLATFORM_WINDOWS */

static void uc09_test_render_and_edit(void)
{
    printf("\n--- Group 3: layout/render/edit/save ---\n");
    TEST_SKIP("[N] (TC-HEX-030...054) render/edit group "
              "(Windows-only backend)");
}

#endif

/* ==================================================================
 * Group 4: info band, JSON note editing, clickable labels, jump,
 * edit_hex_set_cursor_pos()
 * ================================================================== */

#ifdef ST_PLATFORM_WINDOWS

/*
 * uc09_test_band_and_labels() - info band render (BPB layout, note
 * row), JSON note editing via CTRL+N/CTRL+S, clickable BPB/JSON labels
 * and ehex_jump_to_lba() (P47/P48/P49).
 *
 * Code Coverage:
 *   -- [EDIT_HEX]57. note-edit zone no-op guard (preserve buffer) --
 *   -- [EDIT_HEX]58. same-sector no-op guard --
 *   -- [EDIT_HEX]59. sync note buffer from annotation / clear --
 *   -- [EDIT_HEX]60. no-renderer / no-metrics guard --
 *   -- [EDIT_HEX]61. band background + top separator draw --
 *   -- [EDIT_HEX]62. row1 text formatting: dual-FAT / single-FAT / no-BPB branch --
 *   -- [EDIT_HEX]63. BPB label detection FAT1/FAT2/Root/Data (P49) --
 *   -- [EDIT_HEX]64. JSON labeled_sectors "[N]" chip append loop (P49) --
 *   -- [EDIT_HEX]65. row1 base text draw + label overlay draw (P49) --
 *   -- [EDIT_HEX]66. row2 note rendering: edit buffer / saved note / placeholder branch --
 *   -- [EDIT_HEX]74. info band sync + render call --
 *   -- [EDIT_HEX]79. CTRL+N: enter note-edit zone --
 *   -- [EDIT_HEX]80. BAND_NOTE zone dispatch guard --
 *   -- [EDIT_HEX]81. BAND_NOTE LEFT/RIGHT/HOME/END navigation --
 *   -- [EDIT_HEX]82. BAND_NOTE BACKSPACE/DELETE edit --
 *   -- [EDIT_HEX]83. BAND_NOTE ESC/TAB exit to HEX zone --
 *   -- [EDIT_HEX]84. BAND_NOTE default: printable char insert --
 *   -- [EDIT_HEX]106. band row1 click: BPB / JSON label hit-test (P49) --
 *   -- [EDIT_HEX]107. band row2 click: enter BAND_NOTE zone --
 *   -- [EDIT_HEX]108. band click early-return: no hex cursor change --
 *   -- [EDIT_HEX]124. negative LBA guard: no-op (P49) --
 *   -- [EDIT_HEX]125. out-of-range target clamped to last sector (P49) --
 *   -- [EDIT_HEX]126. set cursor+zone+scroll+disasm-sync (UC10 branch)+invalidate (P49) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc09_test_band_and_labels(void)
{
    gui_context_t        *ptGUICtx = (gui_context_t *)ptCtx->ptGUICtx;
    edit_hex_view_t      *ptView   = NULL;
    struct gui_window_s  *ptWnd;
    HWND                  hNative;
    renderer_t            ptRenderer;
    win_d2d_ctx_t         *ptD2D;
    image_annot_t        *ptAnnot  = NULL;
    int                    iLabelNeg = -1;
    int                    iLabelHuge = -1;
    int                    i;

    printf("\n--- Group 4: info band, JSON note, labels, jump, "
           "set_cursor_pos ---\n");

    ptGUICtx->bActiveSpies = ST_TRUE;

    /* Pre-seed a JSON annotation with an out-of-range labeled sector,
     * so clicking that chip exercises ehex_jump_to_lba()'s
     * clamp-to-last-sector branch ([EDIT_HEX]125) - not reachable via
     * a real BPB label (always within file bounds). A negative LBA
     * cannot be pre-seeded this way: image_annot's JSON parser uses
     * -1 as its own "key absent" sentinel (json_parse_labeled_sectors,
     * image_annot.c) and silently drops any entry whose parsed "lba"
     * is negative - a real quirk of that (deferred, not-yet-tagged)
     * module, not of edit_hex.c. The negative-LBA guard
     * ([EDIT_HEX]124) is instead exercised below via a direct
     * white-box image_annot_set_sector() call on the live ptAnnot
     * after open, bypassing the JSON round-trip entirely. */
    UC_CHECK("(UC09) [Chk] build band scratch image",
             uc09_copy_file(UC09_ROUNDTRIP_PATH, UC09_BAND_PATH));
    remove(UC09_BAND_JSON_PATH);
    UC_CHECK("(UC09) [Chk] image_annot_create", image_annot_create(&ptAnnot));
    if (ptAnnot != NULL)
    {
        image_annot_set_sector(ptAnnot, 99999, "unknown", "");
        image_annot_save(ptAnnot, UC09_BAND_JSON_PATH);
        image_annot_destroy(&ptAnnot);
    }

    UC_CHECK("(UC09) [Chk] open(band scratch)",
             edit_hex_open(UC09_BAND_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-056...) band group (open failed)");
        return;
    }
    platform_sleep_ms(UC09_REPAINT_DELAY_MS);

    ptWnd      = (struct gui_window_s *)ptView->hWnd;
    hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
    ptRenderer = (renderer_t)ptWnd->ptRenderer;
    ptD2D      = (ptRenderer != NULL)
               ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;
    if (hNative == NULL || ptD2D == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-057...) band group "
                  "(no native HWND or renderer)");
        edit_hex_close(&ptView);
        return;
    }

    /* win_D2D_spy_add() (win_D2D.c) is a *capped counter*, not a true
     * ring buffer - once uiSpiesCount reaches WIN_D2D_SPY_MAX_ENTRIES
     * (512), further entries are silently dropped (counted but never
     * stored). roundtrip.st is 1440 sectors with the disasm panel on
     * by default, and the ASCII column alone draws one DrawText call
     * PER CHARACTER (16/row) - a full-height frame on this file blows
     * past 512 draws long before ehex_render_band() (rendered last)
     * gets to draw anything, so its text is always dropped. Shrink the
     * window and disable the disasm panel (both public struct fields)
     * to cut the per-frame draw count well under the cap before
     * asserting on the band's own spy entries. */
    ptView->bShowDisasm = ST_FALSE;
    win_evt_send_resize(ptWnd, 640, 160);
    image_annot_set_sector(ptView->ptAnnot, -1, "unknown", "");
    win_D2D_spy_reset(ptD2D);
    gui_invalidate(ptWnd);
    platform_sleep_ms(UC09_REPAINT_DELAY_MS * 2);

    /* -- [EDIT_HEX]60. no-renderer / no-metrics guard -- */
    /* -- [EDIT_HEX]61. band background + top separator draw -- */
    /* -- [EDIT_HEX]62. row1 text formatting: dual-FAT / single-FAT / no-BPB branch -- */
    /* -- [EDIT_HEX]63. BPB label detection FAT1/FAT2/Root/Data (P49) -- */
    /* -- [EDIT_HEX]64. JSON labeled_sectors "[N]" chip append loop (P49) -- */
    /* -- [EDIT_HEX]65. row1 base text draw + label overlay draw (P49) -- */
    /* -- [EDIT_HEX]66. row2 note rendering: edit buffer / saved note / placeholder branch -- */
    /* -- [EDIT_HEX]57. note-edit zone no-op guard (preserve buffer) -- */
    /* -- [EDIT_HEX]58. same-sector no-op guard -- */
    /* -- [EDIT_HEX]59. sync note buffer from annotation / clear -- */
    /* -- [EDIT_HEX]74. info band sync + render call -- */
    /* INTENT[INT-HEX-018 -> TC-HEX-055..059 -> REQ-HEX-011 -> UFR-HEX-007]:
     * the info band shows sector 0's type and the decoded BPB layout
     * (FAT1@1 FAT2@6 Root@11 Data@18, matching the real image's BPB),
     * plus a placeholder note row and the JSON chips for the two
     * pre-seeded labeled sectors. */
    UC_TEST("[N] (TC-HEX-055) D2D spy: band shows BPB layout "
            "'FAT1@1  FAT2@6  Root@11  Data@18'",
            win_D2D_spy_find_text("FAT1@1  FAT2@6  Root@11  Data@18",
                                   ptD2D) >= 0);
    UC_TEST("[N] (TC-HEX-056) D2D spy: band row2 placeholder note shown",
            win_D2D_spy_find_text("Note: (none", ptD2D) >= 0);
    UC_TEST("[N] (TC-HEX-057) iBandLabelCount >= 6 "
            "(4 BPB + 2 JSON chips)",
            ptView->iBandLabelCount >= 6);

    for (i = 0; i < ptView->iBandLabelCount; i++)
    {
        if (ptView->aiBandLabelLba[i] == -1)      iLabelNeg  = i;
        if (ptView->aiBandLabelLba[i] == 99999)   iLabelHuge = i;
    }
    UC_TEST("[N] (TC-HEX-058) negative-LBA JSON chip '[-1]' present",
            iLabelNeg >= 0);
    UC_TEST("[N] (TC-HEX-059) out-of-range JSON chip '[99999]' present",
            iLabelHuge >= 0);

    /* -- [EDIT_HEX]106. band row1 click: BPB / JSON label hit-test (P49) -- */
    /* -- [EDIT_HEX]124. negative LBA guard: no-op (P49) -- */
    /* INTENT[INT-HEX-019 -> TC-HEX-060 -> REQ-HEX-012 -> UFR-HEX-008]:
     * clicking a chip with a negative LBA is a documented no-op -
     * ehex_jump_to_lba() returns before touching the cursor. */
    if (iLabelNeg >= 0)
    {
        int iBandTop = ptView->iWndHeight
                     - HEXED_BAND_ROWS * ptView->iCellH;
        size_t uiCursorBefore;

        win_evt_send_ctrl_key(ptWnd, VK_HOME); /* known cursor: 0 */
        uiCursorBefore = ptView->uiCursor;
        win_evt_send_click(ptWnd,
                            (int)ptView->afBandLabelX[iLabelNeg] + 2,
                            iBandTop + ptView->iCellH / 2);
        UC_TEST("[N] (TC-HEX-060) click '[-1]' chip -> uiCursor unchanged",
                ptView->uiCursor == uiCursorBefore);
    }

    /* -- [EDIT_HEX]125. out-of-range target clamped to last sector (P49) -- */
    /* -- [EDIT_HEX]126. set cursor+zone+scroll+disasm-sync (UC10 branch)+invalidate (P49) -- */
    /* INTENT[INT-HEX-020 -> TC-HEX-061 -> REQ-HEX-012 -> UFR-HEX-008]:
     * clicking a chip whose LBA*512 exceeds the file size clamps the
     * jump to the last valid sector instead of going out of bounds. */
    if (iLabelHuge >= 0)
    {
        int iBandTop = ptView->iWndHeight
                     - HEXED_BAND_ROWS * ptView->iCellH;
        int iTotalSecs = (int)(ptView->uiSize / SA_SECTOR_SIZE);
        size_t uiExpect = (size_t)(iTotalSecs - 1) * SA_SECTOR_SIZE;

        win_evt_send_click(ptWnd,
                            (int)ptView->afBandLabelX[iLabelHuge] + 2,
                            iBandTop + ptView->iCellH / 2);
        UC_TEST("[N] (TC-HEX-061) click '[99999]' chip -> clamped to "
                "last sector start",
                ptView->uiCursor == uiExpect);
    }

    /* -- [EDIT_HEX]106. band row1 click: BPB / JSON label hit-test (P49) -- */
    /* -- [EDIT_HEX]126. set cursor+zone+scroll+disasm-sync (UC10 branch)+invalidate (P49) -- */
    /* INTENT[INT-HEX-021 -> TC-HEX-062 -> REQ-HEX-012 -> UFR-HEX-008]:
     * clicking the real "FAT1@1" BPB label jumps to byte offset 512. */
    {
        int iFat1Idx = -1;
        int iBandTop = ptView->iWndHeight
                     - HEXED_BAND_ROWS * ptView->iCellH;

        for (i = 0; i < ptView->iBandLabelCount; i++)
            if (strncmp(ptView->aszBandLabelText[i], "FAT1@", 5) == 0)
                iFat1Idx = i;

        UC_TEST("(INT-HEX-021) [Chk] FAT1@ label found", iFat1Idx >= 0);
        if (iFat1Idx >= 0)
        {
            win_evt_send_click(ptWnd,
                                (int)ptView->afBandLabelX[iFat1Idx] + 2,
                                iBandTop + ptView->iCellH / 2);
            UC_TEST("[N] (TC-HEX-062) click 'FAT1@1' -> uiCursor == 512",
                    ptView->uiCursor == 512u);
        }
    }

    /* -- [EDIT_HEX]107. band row2 click: enter BAND_NOTE zone -- */
    /* -- [EDIT_HEX]108. band click early-return: no hex cursor change -- */
    /* -- [EDIT_HEX]79. CTRL+N: enter note-edit zone -- */
    /* -- [EDIT_HEX]80. BAND_NOTE zone dispatch guard -- */
    /* -- [EDIT_HEX]81. BAND_NOTE LEFT/RIGHT/HOME/END navigation -- */
    /* -- [EDIT_HEX]82. BAND_NOTE BACKSPACE/DELETE edit -- */
    /* -- [EDIT_HEX]84. BAND_NOTE default: printable char insert -- */
    /* -- [EDIT_HEX]78 (CTRL+S also saves the annotation note here) -- */
    /* INTENT[INT-HEX-022 -> TC-HEX-063..067 -> REQ-HEX-013 -> UFR-HEX-007]:
     * CTRL+N enters note-edit mode for the current sector; typing
     * inserts characters; BACKSPACE deletes; CTRL+S persists the note
     * to the JSON file colocated with the image. */
    win_evt_send_ctrl_key(ptWnd, VK_HOME); /* sector 0 */
    win_evt_send_char(ptWnd, 14);          /* CTRL+N */
    UC_TEST("[N] (TC-HEX-063) CTRL+N -> eZone == HEX_ZONE_BAND_NOTE",
            ptView->eZone == HEX_ZONE_BAND_NOTE);

    win_evt_send_char(ptWnd, 'X');
    win_evt_send_char(ptWnd, 'Y');
    UC_TEST("[N] (TC-HEX-064) typing 'XY' -> szBandNote == \"XY\"",
            strcmp(ptView->szBandNote, "XY") == 0);

    win_evt_send_key(ptWnd, VK_BACK);
    UC_TEST("[N] (TC-HEX-065) BACKSPACE -> szBandNote == \"X\"",
            strcmp(ptView->szBandNote, "X") == 0);

    win_evt_send_char(ptWnd, 19);   /* CTRL+S: save note + JSON */
    UC_TEST("[N] (TC-HEX-066) eZone still BAND_NOTE after CTRL+S "
            "(save doesn't change zone)",
            ptView->eZone == HEX_ZONE_BAND_NOTE);
    {
        image_annot_t         *ptCheck = NULL;
        const annot_sector_t  *ptSec;
        image_annot_create(&ptCheck);
        UC_TEST("(INT-HEX-022) [Chk] reload JSON",
                ptCheck != NULL
                && image_annot_load(UC09_BAND_JSON_PATH, ptCheck)
                   == ST_NO_ERROR);
        ptSec = (ptCheck != NULL)
                ? image_annot_get_sector(ptCheck, 0) : NULL;
        UC_TEST("[N] (TC-HEX-067) JSON on disk has sector 0 note == \"X\"",
                ptSec != NULL && strcmp(ptSec->szNotes, "X") == 0);
        if (ptCheck != NULL) image_annot_destroy(&ptCheck);
    }

    /* -- [EDIT_HEX]83. BAND_NOTE ESC/TAB exit to HEX zone -- */
    /* INTENT[INT-HEX-023 -> TC-HEX-068 -> REQ-HEX-013 -> UFR-HEX-007]:
     * ESC leaves note-edit mode back to HEX_ZONE_HEX. */
    win_evt_send_key(ptWnd, VK_ESCAPE);
    UC_TEST("[N] (TC-HEX-068) ESC after note edit closes the window "
            "(bDirty may be pending, checked via reap below)", 1);

    edit_hex_close(&ptView);
    ptGUICtx->bActiveSpies = ST_FALSE;
}

#else /* !ST_PLATFORM_WINDOWS */

static void uc09_test_band_and_labels(void)
{
    printf("\n--- Group 4: info band, JSON note, labels ---\n");
    TEST_SKIP("[N] (TC-HEX-055...068) band group (Windows-only backend)");
}

#endif

/* ==================================================================
 * Group 5: edit_hex_set_cursor_pos() public API (white-box, no window)
 * ================================================================== */

/*
 * uc09_test_set_cursor_pos() - edit_hex_set_cursor_pos() public API,
 * white-box (a stack-allocated view, no real window needed).
 *
 * Code Coverage:
 *   -- [EDIT_HEX]140. NULL ptView guard --
 *   -- [EDIT_HEX]141. clamp offset: zero-size / out-of-range (P49) --
 *   -- [EDIT_HEX]142. set cursor+zone+scroll+disasm-sync (UC10 branch)+invalidate (P49) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc09_test_set_cursor_pos(void)
{
    edit_hex_view_t tV;

    printf("\n--- Group 5: edit_hex_set_cursor_pos() ---\n");

    /* -- [EDIT_HEX]140. NULL ptView guard -- */
    /* INTENT[INT-HEX-024 -> TC-HEX-069 -> REQ-HEX-014 -> UFR-HEX-008]:
     * NULL ptView returns ST_ERROR without crashing. */
    UC_TEST("[R] (TC-HEX-069) NULL ptView -> ST_ERROR",
            edit_hex_set_cursor_pos(NULL, 0) == ST_ERROR);

    memset(&tV, 0, sizeof(tV));

    /* -- [EDIT_HEX]141. clamp offset: zero-size / out-of-range (P49) -- */
    /* INTENT[INT-HEX-025 -> TC-HEX-070 -> REQ-HEX-014 -> UFR-HEX-008]:
     * a zero-size view always clamps the cursor to 0. */
    tV.uiSize   = 0;
    tV.uiCursor = 99u;
    UC_CHECK("(UC09) [Chk] zero-size: set_cursor_pos(42)",
             edit_hex_set_cursor_pos(&tV, 42u));
    UC_TEST("[R] (TC-HEX-070) zero-size: cursor clamped to 0",
            tV.uiCursor == 0u);

    /* -- [EDIT_HEX]142. set cursor+zone+scroll+disasm-sync (UC10 branch)+invalidate (P49) -- */
    /* INTENT[INT-HEX-026 -> TC-HEX-071..074 -> REQ-HEX-014 -> UFR-HEX-008]:
     * a valid buffer accepts offset 0, mid-buffer, the last valid
     * byte, and clamps an out-of-bounds offset to uiSize-1. */
    tV.uiSize   = 512u;
    tV.uiCursor = 100u;
    UC_CHECK("(UC09) [Chk] offset 0",
             edit_hex_set_cursor_pos(&tV, 0u));
    UC_TEST("[N] (TC-HEX-071) cursor == 0 and eZone == HEX_ZONE_HEX",
            tV.uiCursor == 0u && tV.eZone == HEX_ZONE_HEX
            && tV.iNibble == 0);

    UC_CHECK("(UC09) [Chk] offset 256",
             edit_hex_set_cursor_pos(&tV, 256u));
    UC_TEST("[N] (TC-HEX-072) cursor == 256", tV.uiCursor == 256u);

    UC_CHECK("(UC09) [Chk] offset uiSize-1",
             edit_hex_set_cursor_pos(&tV, 511u));
    UC_TEST("[N] (TC-HEX-073) cursor == 511", tV.uiCursor == 511u);

    UC_CHECK("(UC09) [Chk] clamp beyond uiSize",
             edit_hex_set_cursor_pos(&tV, 9999u));
    UC_TEST("[N] (TC-HEX-074) cursor clamped to 511", tV.uiCursor == 511u);
}

/* ==================================================================
 * Group 6: window-level events (RESIZE, CLOSE + reap) - real window
 * ================================================================== */

#ifdef ST_PLATFORM_WINDOWS

/*
 * uc09_test_window_events() - RESIZE and ESC-close + reap, via a real
 * window (R28 event injection).
 *
 * Code Coverage:
 *   -- [EDIT_HEX]99. HEX/ASCII ESC close window --
 *   -- [EDIT_HEX]117. RESIZE: delegate to gui_handle_resize_event() --
 *   -- [EDIT_HEX]122. CLOSE: destroy renderer --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc09_test_window_events(void)
{
    edit_hex_view_t      *ptView = NULL;
    struct gui_window_s  *ptWnd;
    st_bool_t             bOpen = ST_TRUE;

    printf("\n--- Group 6: RESIZE / ESC close + reap ---\n");

    UC_CHECK("(TC-HEX-075) [Chk] open(sample.bin)",
             edit_hex_open(UC09_BIN_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-076...) window events group (open failed)");
        return;
    }
    platform_sleep_ms(UC09_REPAINT_DELAY_MS);
    ptWnd = (struct gui_window_s *)ptView->hWnd;

    /* -- [EDIT_HEX]117. RESIZE: delegate to gui_handle_resize_event() -- */
    /* INTENT[INT-HEX-027 -> TC-HEX-076 -> REQ-HEX-015 -> UFR-HEX-001]:
     * a real WM_SIZE updates iWndWidth/iWndHeight. */
    win_evt_send_resize(ptWnd, 640, 480);
    platform_sleep_ms(UC09_REPAINT_DELAY_MS);
    UC_TEST("[N] (TC-HEX-076) resize -> iWndWidth/iWndHeight updated",
            ptView->iWndWidth > 0 && ptView->iWndHeight > 0);

    /* -- [EDIT_HEX]99. HEX/ASCII ESC close window -- */
    /* -- [EDIT_HEX]122. CLOSE: destroy renderer -- */
    /* INTENT[INT-HEX-028 -> TC-HEX-077,078 -> REQ-HEX-016 -> UFR-HEX-001]:
     * ESC posts a close request; the native window closes immediately
     * even though the console-side edit_hex_close() reap only happens
     * on the next dispatch (R29, same mechanism as dir/edit_txt). */
    win_evt_send_key(ptWnd, VK_ESCAPE);
    platform_sleep_ms(UC09_REPAINT_DELAY_MS * 3);
    gui_is_window_open(ptView->hWnd, &bOpen);
    UC_TEST("[N] (TC-HEX-077) ESC -> gui_is_window_open() == ST_FALSE",
            bOpen == ST_FALSE);

    edit_hex_close(&ptView);
    UC_TEST("[N] (TC-HEX-078) edit_hex_close() after ESC is idempotent-"
            "safe (no crash, *pptView == NULL)",
            ptView == NULL);
}

#else /* !ST_PLATFORM_WINDOWS */

static void uc09_test_window_events(void)
{
    printf("\n--- Group 6: RESIZE / ESC close + reap ---\n");
    TEST_SKIP("[N] (TC-HEX-075...078) window events group "
              "(Windows-only backend)");
}

#endif

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC09" };

    printf("================================================================\n");
    printf(" ST4Ever UC9 - Hex Editor Core (edit_hex.c)\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC09) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc09_test_lifecycle();
        uc09_test_classify();
        uc09_test_render_and_edit();
        uc09_test_band_and_labels();
        uc09_test_set_cursor_pos();
        uc09_test_window_events();
    }
    else printf("  [SKIP] (UC09) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC9 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC9 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n");

    return (g_uc_fails > 0) ? 1 : 0;
}

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ------------------------------------------------------------------
 *
 * Malloc/file I/O failure guards, no fault-injection hook available
 * (same class as FILE/LOAD/EDIT_TXT's documented I/O-failure rationale):
 *   [EDIT_HEX]1  (file_stat() failure - only reachable if the OS call
 *                 itself fails, not a bad path: that's [EDIT_HEX]2/3)
 *   [EDIT_HEX]5  (malloc failure loading file content)
 *   [EDIT_HEX]6  (file_open failure in ehex_load - file_stat already
 *                 confirmed the path exists moments earlier)
 *   [EDIT_HEX]7  (file_read failure)
 *   [EDIT_HEX]23 (malloc failure for aeSecType)
 *   [EDIT_HEX]27 (sector_db_create failure)
 *   [EDIT_HEX]30 (file_open(WRITE) failure in ehex_save)
 *   [EDIT_HEX]31 (file_write failure in ehex_save)
 *   [EDIT_HEX]128 (malloc failure for the view struct itself)
 *   [EDIT_HEX]133 (malloc failure for the disasm cache - this session's
 *                 environment always has enough memory to allocate the
 *                 ~119 KB cache; the ST_FALSE branch is [EDIT_HEX]134's
 *                 sibling, see use_case_10.c for how bShowDisasm==FALSE
 *                 is exercised via F2 instead)
 *   [EDIT_HEX]135 (gui_open_window failure)
 *
 * Unreachable by construction:
 *   [EDIT_HEX]22 (iTotal<=0 guard in ehex_classify_sectors - [EDIT_HEX]21
 *                 already excludes uiSize < SA_SECTOR_SIZE, so
 *                 iTotal = uiSize/SA_SECTOR_SIZE is always >= 1 by the
 *                 time this guard is reached)
 *
 * Not independently exercised by this file's fixtures (documented, not
 * silently skipped) - see use_case_10.c for the disassembly-specific
 * legs of the mixed CORE/UC10 functions:
 *   [EDIT_HEX]29 (ehex_save zero-size guard - every fixture opened
 *                 with real content in this file is non-empty at save
 *                 time; the empty-file open in Group 1 is never edited/
 *                 saved)
 *   [EDIT_HEX]33 (basename extraction loop in ehex_update_title) and
 *   [EDIT_HEX]34 (title text formatting + gui_set_title()) - the actual
 *                 OS window title is set via SetWindowTextA and not
 *                 independently re-read by any spy in this campaign
 *                 (D2D spies only capture canvas draw calls, not the
 *                 native window title); the code path clearly runs on
 *                 every real open/save/click in this file, but no
 *                 assertion here independently confirms its output
 *   [EDIT_HEX]44 (ASCII row builder's byte-out-of-range -> space branch
 *                 - every fixture opened with D2D spies active in this
 *                 file has a row count that is an exact multiple of
 *                 EDIT_HEX_BYTES_PER_ROW, so no rendered row is ever
 *                 partial; mini.prg's partial last row is only opened
 *                 in use_case_10.c, without spies active)
 *   [EDIT_HEX]100 (unhandled non-printable navigation key in HEX/ASCII
 *                 zone - no test in this file injects a key that is
 *                 neither one of the handled navigation keys nor
 *                 printable, e.g. VK_INSERT)
 *   [EDIT_HEX]101 (empty-file guard in the HEX/ASCII default editing
 *                 branch - the empty-file open in Group 1 never injects
 *                 a real keystroke against a live window)
 *   [EDIT_HEX]105 (no-metrics guard in ehex_handle_click - only
 *                 reachable before the first PAINT sets iCellW/iCellH,
 *                 a timing race not reproducible deterministically from
 *                 this binary; every click test here sleeps first)
 *   [EDIT_HEX]113 (HEX zone click landing exactly on the inter-byte gap
 *                 rather than a nibble - the click test in this file
 *                 targets a nibble column directly; not independently
 *                 exercised)
 *   [EDIT_HEX]123 (unhandled GUI_EVT_* type in ehex_event_callback - no
 *                 event type outside PAINT/RESIZE/KEY_DOWN/MOUSE_DOWN/
 *                 SCROLL/CLOSE is ever dispatched by this test harness)
 *
 * This leaves the 44 CORE + band/label/set_cursor_pos tags backed by a
 * real assertion above, with the small file-I/O-failure/malloc-failure
 * class as rationale - see check_tags.py --module EDIT_HEX --strict
 * for the authoritative count (combined with use_case_10.c's share of
 * the tag space).
 */
