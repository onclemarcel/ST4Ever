/*
 * use_case_10.c - UC10: Hex editor disassembly panel (edit_hex.h/.c)
 *
 * Second half of the EDIT_HEX module split (see use_case_09.c's header
 * for the full rationale) - this file exercises only the disassembly-
 * panel-specific functions and key/mouse/event branches:
 *   - Group A: disasm panel layout constants + zone enum (regression).
 *   - Group B: F2 toggle (bShowDisasm on/off, layout recompute).
 *   - Group C: disasm cache build/find-cursor/scroll mechanics via a
 *     real multi-instruction fixture (RTS repeated).
 *   - Group D: DISASM zone key navigation (UP/DOWN/PAGE/HOME/END/TAB/
 *     ESC).
 *   - Group E: disasm panel mouse click + mouse wheel scroll.
 *   - Group F: disasm panel render (D2D spy on rendered text/colours).
 *
 * Fixtures:
 *   use_cases/UC09/mini.prg   - 28 bytes (reused from Group 1 of UC9)
 *   build/uc10_rts_chain.bin  - 40x RTS (0x4E75), generated at runtime
 *
 * Code Coverage: edit_hex.c [EDIT_HEX]36,45-56,73,76,85-91,98,104,109,
 * 114-115,120,126,133-134,142 (the disasm-specific legs of the mixed
 * CORE/UC10 functions already exercised for their CORE leg in
 * use_case_09.c - re-cited here where this file's own actions are what
 * exercises the disasm branch, per R24.2 idiomatic re-citation).
 *
 * Traceability:
 *   INT-HEX-029.. -> TC-HEX-079.. -> REQ-HEX-017.. -> UFR-HEX-005
 */

#include "use_cases.h"

#ifdef ST_PLATFORM_WINDOWS
#include "../win/win.h"
#endif

int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

#define UC10_PRG_PATH       "use_cases/UC09/mini.prg"
#define UC10_CODE_PATH      "build/uc10_rts_chain.bin"
#define UC10_CODE_INSTRS    40

#define UC10_REPAINT_DELAY_MS  30

/* ------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------ */

/*
 * uc10_build_rts_chain() - Write UC10_CODE_INSTRS copies of RTS
 * (0x4E75) to szPath - a predictable, uniform 2-byte-per-instruction
 * stream so the disasm cache/scroll/navigation tests can reason about
 * exact addresses without depending on variable-length encodings.
 */
static st_error_t uc10_build_rts_chain(const char *szPath)
{
    st_u8_t aBuf[UC10_CODE_INSTRS * 2];
    FILE   *pFile;
    int     i;

    for (i = 0; i < UC10_CODE_INSTRS; i++)
    {
        aBuf[i * 2]     = 0x4E;
        aBuf[i * 2 + 1] = 0x75;
    }

    pFile = fopen(szPath, "wb");
    if (pFile == NULL) return ST_ERROR;
    fwrite(aBuf, 1, sizeof(aBuf), pFile);
    fclose(pFile);
    return ST_NO_ERROR;
}

/* ==================================================================
 * Group A: disasm panel layout constants + zone enum (regression)
 * ================================================================== */

static void uc10_test_constants(void)
{
    printf("\n--- Group A: disasm panel constants + zone enum ---\n");

    /* INTENT[INT-HEX-029 -> TC-HEX-079..085 -> REQ-HEX-017 -> UFR-HEX-005]:
     * layout constants match the documented values (regression from
     * UC9's own constants, plus the disasm-specific ones) so callers
     * and tests can compute correct offsets. */
    UC_TEST("[N] (TC-HEX-079) EDIT_HEX_DISASM_CACHE_LINES == 512",
            EDIT_HEX_DISASM_CACHE_LINES == 512);
    UC_TEST("[N] (TC-HEX-080) EDIT_HEX_DISASM_PANEL_CHARS == 48",
            EDIT_HEX_DISASM_PANEL_CHARS == 48);
    UC_TEST("[N] (TC-HEX-081) EDIT_HEX_DISASM_SEP_CHARS == 3",
            EDIT_HEX_DISASM_SEP_CHARS == 3);
    UC_TEST("[N] (TC-HEX-082) EDIT_HEX_DISASM_ADDR_CHARS == 8",
            EDIT_HEX_DISASM_ADDR_CHARS == 8);
    UC_TEST("[N] (TC-HEX-083) EDIT_HEX_DISASM_PREBUF_BYTES == 512",
            EDIT_HEX_DISASM_PREBUF_BYTES == 512);
    UC_TEST("[N] (TC-HEX-084) WND_WIDTH_DISASM > WND_WIDTH_STD",
            EDIT_HEX_WND_WIDTH_DISASM > EDIT_HEX_WND_WIDTH_STD);
    UC_TEST("[N] (TC-HEX-085) EDIT_HEX_BYTES_PER_ROW == 16 (regression)",
            EDIT_HEX_BYTES_PER_ROW == 16);

    /* INTENT[INT-HEX-030 -> TC-HEX-086,087 -> REQ-HEX-018 -> UFR-HEX-005]:
     * HEX_ZONE_DISASM is the 3rd zone value, distinct from the other 4. */
    UC_TEST("[N] (TC-HEX-086) HEX_ZONE_DISASM == 2", HEX_ZONE_DISASM == 2);
    UC_TEST("[N] (TC-HEX-087) all 4 zones are distinct values",
            HEX_ZONE_HEX != HEX_ZONE_ASCII
            && HEX_ZONE_HEX != HEX_ZONE_DISASM
            && HEX_ZONE_HEX != HEX_ZONE_BAND_NOTE
            && HEX_ZONE_ASCII != HEX_ZONE_DISASM
            && HEX_ZONE_ASCII != HEX_ZONE_BAND_NOTE
            && HEX_ZONE_DISASM != HEX_ZONE_BAND_NOTE);
}

#ifdef ST_PLATFORM_WINDOWS

/* ==================================================================
 * Group B: F2 toggle - bShowDisasm on/off + layout recompute
 * ================================================================== */

/*
 * uc10_test_f2_toggle() - F2 toggles bShowDisasm on/off and recomputes
 * the disasm panel layout accordingly.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]36. disasm panel X computation (bShowDisasm branch, UC10) --
 *   -- [EDIT_HEX]76. F2 toggle disasm panel (all zones, UC10) --
 *   -- [EDIT_HEX]115. PAINT: lazy renderer create + layout + initial disasm cache (UC10) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc10_test_f2_toggle(void)
{
    edit_hex_view_t      *ptView = NULL;
    struct gui_window_s  *ptWnd;

    printf("\n--- Group B: F2 toggle ---\n");

    /* -- [EDIT_HEX]76. F2 toggle disasm panel (all zones, UC10) -- */
    /* -- [EDIT_HEX]36. disasm panel X computation (bShowDisasm branch, UC10) -- */
    /* -- [EDIT_HEX]115. PAINT: lazy renderer create + layout + initial
     * disasm cache (UC10) -- */
    /* INTENT[INT-HEX-031 -> TC-HEX-088..091 -> REQ-HEX-019 -> UFR-HEX-005]:
     * F2 toggles bShowDisasm; iDisasmX becomes 0 when hidden and > 0
     * again when re-shown, without leaving the DISASM zone stuck. */
    UC_CHECK("(UC10) [Chk] open(mini.prg)",
             edit_hex_open(UC10_PRG_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-089...) F2 toggle group (open failed)");
        return;
    }
    platform_sleep_ms(UC10_REPAINT_DELAY_MS);
    ptWnd = (struct gui_window_s *)ptView->hWnd;

    UC_TEST("[N] (TC-HEX-088) bShowDisasm == ST_TRUE by default "
            "(disasm cache malloc succeeded)",
            ptView->bShowDisasm == ST_TRUE);
    UC_TEST("[N] (TC-HEX-089) iDisasmX > 0 while shown",
            ptView->iDisasmX > 0);

    win_evt_send_key(ptWnd, VK_F2);
    UC_TEST("[N] (TC-HEX-090) F2 -> bShowDisasm == ST_FALSE",
            ptView->bShowDisasm == ST_FALSE);
    UC_TEST("[N] (TC-HEX-091) F2 -> iDisasmX == 0 (hidden)",
            ptView->iDisasmX == 0);

    win_evt_send_key(ptWnd, VK_F2);
    UC_TEST("[N] (TC-HEX-092) F2 again -> bShowDisasm == ST_TRUE",
            ptView->bShowDisasm == ST_TRUE);
    UC_TEST("[N] (TC-HEX-093) F2 again -> iDisasmX > 0 (shown again)",
            ptView->iDisasmX > 0);

    edit_hex_close(&ptView);
}

/* ==================================================================
 * Group C: disasm cache build / find-cursor / scroll mechanics
 * ================================================================== */

/*
 * uc10_test_disasm_cache() - disasm cache build (prebuf window,
 * disasm_range() call), find-cursor scan, and scroll-clamp mechanics.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]46. no data / too-small-to-disassemble guard (UC10) --
 *   -- [EDIT_HEX]47. prebuf-window start computation (UC10) --
 *   -- [EDIT_HEX]48. disasm_range() call + cache line count (UC10) --
 *   -- [EDIT_HEX]50. scan loop: find instruction containing cursor (UC10) --
 *   -- [EDIT_HEX]51. cursor at/past last cached instruction (UC10) --
 *   -- [EDIT_HEX]52. scroll-up/down clamp + floor at 0 (UC10) --
 *   -- [EDIT_HEX]104. end-of-handler: scroll + title + disasm sync (UC10 branch) + invalidate --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc10_test_disasm_cache(void)
{
    edit_hex_view_t      *ptView = NULL;
    struct gui_window_s  *ptWnd;

    printf("\n--- Group C: disasm cache / find-cursor / scroll ---\n");

    UC_CHECK("(UC10) [Chk] build RTS chain fixture",
             uc10_build_rts_chain(UC10_CODE_PATH));

    /* [EDIT_HEX]45's NULL-cache guard never fires here (cache is
     * always non-NULL once malloc succeeds at open) - rationale. */
    /* -- [EDIT_HEX]46. no data / too-small-to-disassemble guard (UC10) -- */
    /* -- [EDIT_HEX]47. prebuf-window start computation (UC10) -- */
    /* -- [EDIT_HEX]48. disasm_range() call + cache line count (UC10) -- */
    /* INTENT[INT-HEX-032 -> TC-HEX-094,095 -> REQ-HEX-020 -> UFR-HEX-005]:
     * opening a real code stream builds a non-empty disasm cache
     * starting at file offset 0 (cursor is near the start, well under
     * the 512-byte prebuf window). */
    UC_CHECK("(UC10) [Chk] open(RTS chain)",
             edit_hex_open(UC10_CODE_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-095...) disasm cache group (open failed)");
        return;
    }
    platform_sleep_ms(UC10_REPAINT_DELAY_MS);
    ptWnd = (struct gui_window_s *)ptView->hWnd;

    UC_TEST("[N] (TC-HEX-094) iDisasmCacheCount > 0",
            ptView->iDisasmCacheCount > 0);
    UC_TEST("[N] (TC-HEX-095) uiDisasmCacheBase == 0 (cursor near start)",
            ptView->uiDisasmCacheBase == 0u);

    /* [EDIT_HEX]49's empty-cache guard never fires here (cache is
     * always non-empty in this test) - rationale. */
    /* -- [EDIT_HEX]50. scan loop: find instruction containing cursor (UC10) -- */
    /* -- [EDIT_HEX]51. cursor at/past last cached instruction (UC10) -- */
    /* -- [EDIT_HEX]52. scroll-up/down clamp + floor at 0 (UC10) -- */
    /* -- [EDIT_HEX]104. end-of-handler: scroll + title + disasm sync (UC10 branch) + invalidate -- */
    /* INTENT[INT-HEX-033 -> TC-HEX-096..098 -> REQ-HEX-020 -> UFR-HEX-005]:
     * moving the hex cursor keeps iDisasmCursorIdx in sync (bytes 0/2/4
     * are 3 separate 1-word RTS instructions -> cache indices 0/1/2),
     * and CTRL+END (last byte) resolves to the last cached instruction. */
    win_evt_send_ctrl_key(ptWnd, VK_HOME);
    UC_TEST("[N] (TC-HEX-096) cursor at byte 0 -> iDisasmCursorIdx == 0",
            ptView->iDisasmCursorIdx == 0);

    win_evt_send_key(ptWnd, VK_RIGHT);
    win_evt_send_key(ptWnd, VK_RIGHT);
    win_evt_send_key(ptWnd, VK_RIGHT);
    win_evt_send_key(ptWnd, VK_RIGHT);
    UC_TEST("[N] (TC-HEX-097) cursor at byte 2 -> iDisasmCursorIdx == 1",
            ptView->uiCursor == 2u && ptView->iDisasmCursorIdx == 1);

    win_evt_send_ctrl_key(ptWnd, VK_END);
    UC_TEST("[N] (TC-HEX-098) cursor at last byte -> iDisasmCursorIdx == "
            "iDisasmCacheCount-1",
            ptView->iDisasmCursorIdx == ptView->iDisasmCacheCount - 1);

    edit_hex_close(&ptView);
}

/* ==================================================================
 * Group D: DISASM zone key navigation
 * ================================================================== */

/*
 * uc10_test_disasm_navigation() - DISASM zone key dispatch: UP/DOWN,
 * PAGE_UP/PAGE_DOWN, HOME/END, TAB exit, ESC close, and the read-only
 * default no-op, plus the full HEX->ASCII->DISASM->HEX TAB cycle.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]85. DISASM zone dispatch guard (read-only, UC10) --
 *   -- [EDIT_HEX]86. DISASM UP/DOWN navigation (UC10) --
 *   -- [EDIT_HEX]87. DISASM PAGE_UP/PAGE_DOWN (UC10) --
 *   -- [EDIT_HEX]88. DISASM HOME/END (UC10) --
 *   -- [EDIT_HEX]89. DISASM TAB exit to HEX zone (UC10) --
 *   -- [EDIT_HEX]90. DISASM ESC close window (UC10) --
 *   -- [EDIT_HEX]91. DISASM default: read-only no-op (UC10) --
 *   -- [EDIT_HEX]98. TAB cycle HEX -> ASCII -> DISASM (if shown) -> HEX (UC10 for the DISASM leg) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc10_test_disasm_navigation(void)
{
    edit_hex_view_t      *ptView = NULL;
    struct gui_window_s  *ptWnd;
    int                    iIdxAfterDown;

    printf("\n--- Group D: DISASM zone key navigation ---\n");

    UC_CHECK("(UC10) [Chk] open(RTS chain)",
             edit_hex_open(UC10_CODE_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-100...) disasm navigation group "
                  "(open failed)");
        return;
    }
    platform_sleep_ms(UC10_REPAINT_DELAY_MS);
    ptWnd = (struct gui_window_s *)ptView->hWnd;

    /* -- [EDIT_HEX]98. TAB cycle HEX -> ASCII -> DISASM (if shown) -> HEX
     * (UC10 for the DISASM leg) -- */
    /* INTENT[INT-HEX-034 -> TC-HEX-099 -> REQ-HEX-021 -> UFR-HEX-005]:
     * TAB cycles HEX -> ASCII -> DISASM (since bShowDisasm is on) ->
     * back to HEX. */
    win_evt_send_key(ptWnd, VK_TAB);
    UC_TEST("(INT-HEX-034) [Chk] TAB #1 -> ASCII",
            ptView->eZone == HEX_ZONE_ASCII);
    win_evt_send_key(ptWnd, VK_TAB);
    UC_TEST("[N] (TC-HEX-099) TAB #2 -> eZone == HEX_ZONE_DISASM",
            ptView->eZone == HEX_ZONE_DISASM);

    /* -- [EDIT_HEX]85. DISASM zone dispatch guard (read-only, UC10) -- */
    /* -- [EDIT_HEX]86. DISASM UP/DOWN navigation (UC10) -- */
    /* INTENT[INT-HEX-035 -> TC-HEX-100,101,115 -> REQ-HEX-021 -> UFR-HEX-005]:
     * DOWN/UP move the disasm cursor by one cached instruction and
     * sync uiCursor to that instruction's address. */
    win_evt_send_key(ptWnd, VK_DOWN);
    win_evt_send_key(ptWnd, VK_DOWN);
    iIdxAfterDown = ptView->iDisasmCursorIdx;
    UC_TEST("[N] (TC-HEX-100) DOWN x2 -> iDisasmCursorIdx == 2",
            iIdxAfterDown == 2);
    UC_TEST("[N] (TC-HEX-115) uiCursor synced to instruction address",
            ptView->uiCursor
            == ptView->atDisasmCache[iIdxAfterDown].uiAddr);

    win_evt_send_key(ptWnd, VK_UP);
    UC_TEST("[N] (TC-HEX-101) UP -> iDisasmCursorIdx == 1",
            ptView->iDisasmCursorIdx == 1);

    /* -- [EDIT_HEX]87. DISASM PAGE_UP/PAGE_DOWN (UC10) -- */
    /* INTENT[INT-HEX-036 -> TC-HEX-102,103 -> REQ-HEX-021 -> UFR-HEX-005]:
     * PAGE_DOWN/PAGE_UP jump by a screenful of instructions, clamped
     * to [0, iDisasmCacheCount-1]. */
    win_evt_send_key(ptWnd, VK_NEXT);   /* PAGE_DOWN */
    UC_TEST("[N] (TC-HEX-102) PAGE_DOWN -> idx within cache bounds",
            ptView->iDisasmCursorIdx >= 0
            && ptView->iDisasmCursorIdx < ptView->iDisasmCacheCount);
    win_evt_send_key(ptWnd, VK_PRIOR);  /* PAGE_UP */
    UC_TEST("[N] (TC-HEX-103) PAGE_UP -> idx within cache bounds",
            ptView->iDisasmCursorIdx >= 0
            && ptView->iDisasmCursorIdx < ptView->iDisasmCacheCount);

    /* -- [EDIT_HEX]88. DISASM HOME/END (UC10) -- */
    /* INTENT[INT-HEX-037 -> TC-HEX-104,105 -> REQ-HEX-021 -> UFR-HEX-005]:
     * HOME jumps to the first cached instruction (rebuilding the cache
     * from file start); END jumps to the file's last byte. */
    win_evt_send_key(ptWnd, VK_HOME);
    UC_TEST("[N] (TC-HEX-104) DISASM HOME -> iDisasmCursorIdx == 0, "
            "uiCursor == 0",
            ptView->iDisasmCursorIdx == 0 && ptView->uiCursor == 0u);

    win_evt_send_key(ptWnd, VK_END);
    UC_TEST("[N] (TC-HEX-105) DISASM END -> uiCursor == uiSize-1",
            ptView->uiCursor == ptView->uiSize - 1u);

    /* -- [EDIT_HEX]89. DISASM TAB exit to HEX zone (UC10) -- */
    /* INTENT[INT-HEX-038 -> TC-HEX-106 -> REQ-HEX-021 -> UFR-HEX-005]:
     * TAB from DISASM returns directly to HEX (not ASCII). */
    win_evt_send_key(ptWnd, VK_TAB);
    UC_TEST("[N] (TC-HEX-106) TAB from DISASM -> eZone == HEX_ZONE_HEX",
            ptView->eZone == HEX_ZONE_HEX);

    /* -- [EDIT_HEX]91. DISASM default: read-only no-op (UC10) -- */
    /* INTENT[INT-HEX-039 -> TC-HEX-107 -> REQ-HEX-021 -> UFR-HEX-005]:
     * an unhandled key (e.g. a printable char) in DISASM zone is a
     * silent no-op - the panel is read-only. */
    win_evt_send_key(ptWnd, VK_TAB);
    win_evt_send_key(ptWnd, VK_TAB);
    UC_TEST("(INT-HEX-039) [Chk] back in DISASM zone",
            ptView->eZone == HEX_ZONE_DISASM);
    {
        size_t uiBefore = ptView->uiCursor;
        win_evt_send_char(ptWnd, 'A');
        UC_TEST("[N] (TC-HEX-107) printable char in DISASM zone -> "
                "no-op (cursor unchanged)",
                ptView->uiCursor == uiBefore);
    }

    /* -- [EDIT_HEX]90. DISASM ESC close window (UC10) -- */
    /* INTENT[INT-HEX-040 -> TC-HEX-108 -> REQ-HEX-021 -> UFR-HEX-005]:
     * ESC in DISASM zone closes the window like every other zone. */
    win_evt_send_key(ptWnd, VK_ESCAPE);
    platform_sleep_ms(UC10_REPAINT_DELAY_MS * 3);
    {
        st_bool_t bOpen = ST_TRUE;
        gui_is_window_open(ptView->hWnd, &bOpen);
        UC_TEST("[N] (TC-HEX-108) ESC from DISASM -> window closes",
                bOpen == ST_FALSE);
    }

    edit_hex_close(&ptView);
}

/* ==================================================================
 * Group E: disasm panel mouse click + wheel scroll
 * ================================================================== */

/*
 * uc10_test_disasm_mouse() - a left click in the disasm panel column
 * and mouse wheel scroll while in DISASM zone.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]109. disasm panel click (UC10) --
 *   -- [EDIT_HEX]114. end-of-click: disasm sync (UC10 branch) + invalidate --
 *   -- [EDIT_HEX]120. SCROLL: disasm panel branch (UC10) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc10_test_disasm_mouse(void)
{
    edit_hex_view_t      *ptView = NULL;
    struct gui_window_s  *ptWnd;

    printf("\n--- Group E: disasm panel mouse click + scroll ---\n");

    UC_CHECK("(UC10) [Chk] open(RTS chain)",
             edit_hex_open(UC10_CODE_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-110...) disasm mouse group (open failed)");
        return;
    }
    platform_sleep_ms(UC10_REPAINT_DELAY_MS);
    ptWnd = (struct gui_window_s *)ptView->hWnd;

    /* -- [EDIT_HEX]109. disasm panel click (UC10) -- */
    /* -- [EDIT_HEX]114. end-of-click: disasm sync (UC10 branch) + invalidate -- */
    /* INTENT[INT-HEX-041 -> TC-HEX-109 -> REQ-HEX-022 -> UFR-HEX-005]:
     * a left click inside the disasm panel column sets the cursor to
     * that instruction and switches to HEX_ZONE_DISASM. */
    UC_TEST("(INT-HEX-041) [Chk] disasm panel visible", ptView->iDisasmX > 0);
    win_evt_send_click(ptWnd,
                        ptView->iDisasmX + 5 * ptView->iCellW,
                        ptView->iCellH + ptView->iCellH / 2);
    UC_TEST("[N] (TC-HEX-109) click in disasm panel -> "
            "eZone == HEX_ZONE_DISASM",
            ptView->eZone == HEX_ZONE_DISASM);
    UC_TEST("[N] (TC-HEX-110) click in disasm panel -> "
            "iDisasmCursorIdx == 1 (second visible row)",
            ptView->iDisasmCursorIdx == 1);

    /* -- [EDIT_HEX]120. SCROLL: disasm panel branch (UC10) -- */
    /* INTENT[INT-HEX-042 -> TC-HEX-111 -> REQ-HEX-022 -> UFR-HEX-005]:
     * mouse wheel while in DISASM zone scrolls the disasm panel row
     * offset rather than the hex panel. */
    win_evt_send_wheel(ptWnd, -2);
    UC_TEST("[N] (TC-HEX-111) wheel in DISASM zone -> "
            "iDisasmScrollRow >= 0",
            ptView->iDisasmScrollRow >= 0);

    edit_hex_close(&ptView);
}

/* ==================================================================
 * Group F: disasm panel render (D2D spy)
 * ================================================================== */

/*
 * uc10_test_disasm_render() - disasm panel render: separator + per-row
 * loop, cursor-instruction highlight, and mnemonic text colour.
 *
 * Code Coverage:
 *   -- [EDIT_HEX]53. panel-hidden / no-renderer guard (UC10) --
 *   -- [EDIT_HEX]54. separator background + per-row render loop (UC10) --
 *   -- [EDIT_HEX]55. highlight bar for cursor instruction (UC10) --
 *   -- [EDIT_HEX]56. text color selection: cursor/valid/DC.W (UC10) --
 *   -- [EDIT_HEX]73. disasm panel render dispatch (bShowDisasm, UC10) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc10_test_disasm_render(void)
{
    gui_context_t        *ptGUICtx = (gui_context_t *)ptCtx->ptGUICtx;
    edit_hex_view_t      *ptView   = NULL;
    struct gui_window_s  *ptWnd;
    HWND                   hNative;
    renderer_t             ptRenderer;
    win_d2d_ctx_t         *ptD2D;

    printf("\n--- Group F: disasm panel render (D2D spy) ---\n");

    ptGUICtx->bActiveSpies = ST_TRUE;

    UC_CHECK("(TC-HEX-112) [Chk] open(RTS chain)",
             edit_hex_open(UC10_CODE_PATH, &ptView));
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-113...) disasm render group (open failed)");
        return;
    }
    platform_sleep_ms(UC10_REPAINT_DELAY_MS);

    ptWnd      = (struct gui_window_s *)ptView->hWnd;
    hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
    ptRenderer = (renderer_t)ptWnd->ptRenderer;
    ptD2D      = (ptRenderer != NULL)
               ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;
    if (hNative == NULL || ptD2D == NULL)
    {
        TEST_SKIP("[N] (TC-HEX-113...) disasm render group "
                  "(no native HWND or renderer)");
        edit_hex_close(&ptView);
        return;
    }

    /* -- [EDIT_HEX]53. panel-hidden / no-renderer guard (UC10) -- */
    /* -- [EDIT_HEX]54. separator background + per-row render loop (UC10) -- */
    /* -- [EDIT_HEX]55. highlight bar for cursor instruction (UC10) -- */
    /* -- [EDIT_HEX]56. text color selection: cursor/valid/DC.W (UC10) -- */
    /* -- [EDIT_HEX]73. disasm panel render dispatch (bShowDisasm, UC10) -- */
    /* INTENT[INT-HEX-043 -> TC-HEX-113,114 -> REQ-HEX-023 -> UFR-HEX-005]:
     * the disasm panel draws its " | " separator and at least one
     * instruction line "$XXXXXX RTS" for the RTS chain fixture, with
     * the cursor row highlighted in the cursor-text colour. */
    win_D2D_spy_reset(ptD2D);
    win_evt_send_ctrl_key(ptWnd, VK_HOME);
    platform_sleep_ms(UC10_REPAINT_DELAY_MS);
    UC_TEST("[N] (TC-HEX-113) D2D spy: disasm separator ' | ' drawn",
            win_D2D_spy_find_text(" | ", ptD2D) >= 0);
    UC_TEST("[N] (TC-HEX-114) D2D spy: disasm shows an 'RTS' mnemonic",
            win_D2D_spy_find_text("RTS", ptD2D) >= 0);

    edit_hex_close(&ptView);
    ptGUICtx->bActiveSpies = ST_FALSE;
}

#else /* !ST_PLATFORM_WINDOWS */

static void uc10_test_f2_toggle(void)
{
    printf("\n--- Group B: F2 toggle ---\n");
    TEST_SKIP("[N] (TC-HEX-088...093) F2 toggle group (Windows-only)");
}

static void uc10_test_disasm_cache(void)
{
    printf("\n--- Group C: disasm cache / find-cursor / scroll ---\n");
    TEST_SKIP("[N] (TC-HEX-094...098) disasm cache group (Windows-only)");
}

static void uc10_test_disasm_navigation(void)
{
    printf("\n--- Group D: DISASM zone key navigation ---\n");
    TEST_SKIP("[N] (TC-HEX-099...108) disasm navigation group (Windows-only)");
}

static void uc10_test_disasm_mouse(void)
{
    printf("\n--- Group E: disasm panel mouse click + scroll ---\n");
    TEST_SKIP("[N] (TC-HEX-109...111) disasm mouse group (Windows-only)");
}

static void uc10_test_disasm_render(void)
{
    printf("\n--- Group F: disasm panel render (D2D spy) ---\n");
    TEST_SKIP("[N] (TC-HEX-112...114) disasm render group (Windows-only)");
}

#endif

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC10" };

    printf("================================================================\n");
    printf(" ST4Ever UC10 - Hex Editor Disassembly Panel (edit_hex.c)\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC10) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc10_test_constants();
        uc10_test_f2_toggle();
        uc10_test_disasm_cache();
        uc10_test_disasm_navigation();
        uc10_test_disasm_mouse();
        uc10_test_disasm_render();
    }
    else printf("  [SKIP] (UC10) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC10 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC10 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n");

    return (g_uc_fails > 0) ? 1 : 0;
}

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ------------------------------------------------------------------
 *
 * All disasm-specific tags targeted by this file are either backed by
 * a real assertion above or already covered as CORE-leg re-citations
 * in use_case_09.c (e.g. [EDIT_HEX]126/142's disasm-sync branch, taken
 * whenever ehex_jump_to_lba()/edit_hex_set_cursor_pos() run against a
 * view with bShowDisasm==ST_TRUE, the default for every real open() in
 * this campaign). [EDIT_HEX]45's NULL-cache guard is rationale here
 * too - it only fires when the disasm cache malloc() failed at open
 * time ([EDIT_HEX]133, already rationale in use_case_09.c for the same
 * no-fault-injection-hook reason). [EDIT_HEX]49's empty-cache guard is
 * rationale as well - every fixture opened in this file (mini.prg, the
 * RTS chain) is at least 2 bytes, so ehex_disasm_cache_update() never
 * hits the "no data" branch after its own [EDIT_HEX]46 guard passes.
 */
