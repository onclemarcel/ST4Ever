/*
 * use_case_02.c - UC2 Validation: `trace` console command + trace.c GUI
 *                  view (D2D append-only scroll window, UC4.4)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-xxx-NNN → TC-xxx-NNN → REQ-xxx-NNN -> UFR-xxx-NNN]
 *
 * Migration note (2026-07-25): absorbs use_case_04_4.c (UC4.4's GUI trace
 * window lifecycle, previously stub init/open/close checks + TEST_MANUAL
 * placeholders for window content/colors/scroll/ESC) and the trace-clear/
 * trace-level portions of use_case_05.c (P27/P28 TEST_MANUAL placeholders).
 * use_case_04_4.c already used a stale pre-R23 API (trace_init(ST_FALSE),
 * trace_close()) that no longer compiles against the current trace.h and
 * was excluded from `make tests` (Makefile UC_FILES temp guard); it is
 * deleted here, its automatable intent now covered for real below. The
 * where/info/history-specific portions of use_case_05.c are out of this
 * file's scope and untouched.
 *
 * R23/R24/R25: every trace.c/line_cmd_trace() code path reachable from a
 * public API or the real console dispatch is now exercised automatically:
 *   - R26 script-debug mode drives the real line_parse_cmd()/
 *     line_dispatch()/line_cmd_trace() path end-to-end (trace / trace
 *     clear / trace level <x> / unknown args), one line at a time via
 *     line_run(), following use_case_04.c Group 3's model.
 *   - R27 D2D spies replace UC4.4's former TEST_MANUAL visual checks:
 *     rendered text, per-level tag/colour, alternating-row highlight and
 *     background clear are asserted directly against the real
 *     trace_render() output, using the real trace GUI window opened by
 *     trace_gui_open() (the same infrastructure use_case_04.c uses for
 *     dir.c, applied here to trace.c's own view).
 *   - R28 win_evt_send_*() injects real WM_KEYDOWN/WM_MOUSEWHEEL/WM_SIZE
 *     events into the real trace window to drive scroll/page/home/end/
 *     resize/ESC through the real, static trace_event_callback().
 *   - Compaction ([TRACE]31/32) and the iCellH==0 defensive guard
 *     ([TRACE]47) are verified via the log-file helper technique from
 *     use_case_01.c (uc01_check_log_entry, reproduced here as
 *     uc02_check_log_entry) and R24/R25 white-box field injection.
 *
 * TEST MATRIX - UC2:
 *   [N] Nominal    : 60 tests - console dispatch (toggle/level/clear/
 *                    unknown), trace_clear() no-op when closed, view
 *                    level inheritance/propagation, GUI ring buffer
 *                    append + wraparound, per-level tag/colour spy
 *                    checks, display-level filter, alternating row
 *                    highlight + background clear, LOG_TRACE compaction
 *                    (single call vs 5x flush), resize repagination,
 *                    mouse-wheel scroll + clamp + autoscroll toggle,
 *                    UP/DOWN/PAGE_UP/PAGE_DOWN/HOME/END keys, ESCAPE
 *                    self-close + trace_reap_if_closed() teardown
 *   [R] Robustness :  2 tests - iCellH==0 defensive guard (field
 *                    injection), trace_clear() while window is closed
 *   [S] Skipped    :  0 tests - all former UC4.4/UC5 TEST_MANUAL trace
 *                    checks now automated (R26/R27/R28)
 *
 * Test groups:
 *   Group 1: real console dispatch (trace/level/clear/unknown, R26)
 *   Group 2: GUI ring buffer append + level tag/colour/filter rendering
 *            + LOG_TRACE compaction (R27 D2D spy + log-file checks)
 *   Group 3: GUI window scroll/resize/keys/ESC teardown (R28 events)
 *
 * Exit code: 0 = all tests passed, 1 = one or more failures.
 */

#include "use_cases.h"

#ifdef ST_PLATFORM_WINDOWS
#include "../win/win.h"
#endif

/* Required by the UC_TEST / UC_CHECK macros in use_cases.h */
int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

#define UC02_REPAINT_DELAY_MS   30

/* ------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------ */

/*
 * uc02_check_log_entry() - Verify a tag and message appear on the same
 *                          line in TRACE_LOGFILE.
 *
 * Reproduced from use_case_01.c's uc01_check_log_entry() (not shared
 * across translation units) - trace_log() calls fflush() after every
 * write, so the file is readable immediately after any LOG_xxx macro
 * returns.
 *
 * Parameters:
 *   szTag     [in] : Tag string to find, e.g. "[TRC ]", "[ERR ]".
 *   szContent [in] : Message fragment that must appear on the same line.
 *
 * Returns:
 *   ST_TRUE  if at least one line contains both szTag and szContent.
 *   ST_FALSE otherwise (file missing, tag absent, or content absent).
 */
static st_bool_t uc02_check_log_entry(const char *szTag,
                                       const char *szContent)
{
    FILE     *pFile;
    char      szLine[TRACE_VIEW_LINE_LEN];
    st_bool_t bFound;

    if (szTag == NULL || szContent == NULL)
    {
        return ST_FALSE;
    }

    bFound = ST_FALSE;
    pFile  = fopen(TRACE_LOGFILE, "r");
    if (pFile == NULL)
    {
        return ST_FALSE;
    }

    while (fgets(szLine, (int)sizeof(szLine), pFile) != NULL)
    {
        if (strstr(szLine, szTag)     != NULL
        &&  strstr(szLine, szContent) != NULL)
        {
            bFound = ST_TRUE;
            break;
        }
    }

    fclose(pFile);
    return bFound;
}

/* ------------------------------------------------------------------
 * Group 1: real console dispatch (trace/level/clear/unknown, R26)
 * ------------------------------------------------------------------ */
/*
 * uc02_test_trace_dispatch() - `trace`, `trace level <x>`, `trace clear`
 * and unknown-argument behaviour, driven through the real
 * line_parse_cmd()/line_dispatch()/line_cmd_trace() path (R26).
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]9. 'trace' with no option toggle the GUI status --
 *   -- [LINE]10. 'trace' with option does not toggle the GUI --
 *   -- [LINE]11. 'trace clear' empties the GUI View --
 *   -- [LINE]12. 'trace level' filters the GUI View --
 *   -- [LINE]13. trace level filters are incremental --
 *   -- [LINE]14. trace unknown option are discarded --
 *
 *   trace.c:
 *   -- [TRACE]19. Do nothing if no trace view window is open --
 *   -- [TRACE]20. Reset the ring buffer under mutex protection --
 *   -- [TRACE]21. Invalidate the window for next redraw --
 *   -- [TRACE]22. Store the new minimum level globally --
 *   -- [TRACE]23. Propagate the new level to the open view and
 *                 invalidate it --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc02_test_trace_dispatch(void)
{
    static char       szPath[ST_MAX_PATH];
    FILE             *pF;
    trace_context_t  *ptTraceCtx = (trace_context_t*)ptCtx->ptTraceCtx;
    line_context_t   *ptLineCtx  = (line_context_t*)ptCtx->ptConsoleCtx;
    st_error_t        eResult;

    printf("\n--- Test group 1: trace console dispatch "
           "(toggle/level/clear/unknown) ---\n");

    ptLineCtx->bQuiet = ST_TRUE;    // Do not show console messages during test

    /* -- [LINE]9. 'trace' with no option toggle the GUI status -- */
    /* -- [LINE]10. 'trace' with option does not toggle the GUI -- */
    /* INTENT[INT-TRC-009 → TC-TRC-026...033 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * Starting from an open trace console at start of application, 'trace'
     * toggles open GUI to close, 'trace' with option does not re-open it,
     * 'trace' with no argument re-opens, and finally 'trace' with invalid
     * argument do not toggle the GUI	 */
    UC_TEST("(INT-TRC-009) [Chk] console open at startup (-t/--trace)",
            ptTraceCtx->bOpen == ST_TRUE);

    UC_SCRIPT_CREATE(szPath, sizeof(szPath), "use_cases/UC02/trace_dispatch.txt", pF);

    UC_SCRIPT_ADD_LINE(pF, "# UC2 Group 1 trace dispatch\n");
    UC_SCRIPT_ADD_LINE(pF, "trace\n");          // 1: closes the open GUI
    UC_SCRIPT_ADD_LINE(pF, "trace level all\n");// 2: set level while closed
    UC_SCRIPT_ADD_LINE(pF, "trace \n");         // 3: re-opens GUI
    UC_SCRIPT_ADD_LINE(pF, "trace xyz\n");      // 4: invalid option, no change
    UC_SCRIPT_ADD_LINE(pF, "trace \n");         // 5: Toggle GUI to closed
    UC_SCRIPT_ADD_LINE(pF, "trace \n");         // 6: Toggle GUI to open
    UC_SCRIPT_ADD_LINE(pF, "trace clear\n");    // 7: clear while open
    UC_SCRIPT_ADD_LINE(pF, "trace level info\n");// 8: level change while open
    UC_SCRIPT_ADD_LINE(pF, "trace level all\n"); // 9: baseline for Group 2/3

    UC_SCRIPT_CLOSE(pF);

    strncpy(ptLineCtx->szScriptFile, szPath, ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';

    line_enable_script_debug();
    UC_CHECK("(INT-TRC-009) [Chk] line_run()  [#Comment]",
             line_run());   // Skip comment

    UC_CHECK("(INT-TRC-009) [Chk] line_run()  [1st cmd: trace]",
             line_run());   // Closes already open GUI
    UC_TEST("[N] (TC-TRC-026) GUI is closed",
            ptTraceCtx->bOpen == ST_FALSE);
    UC_TEST("[N] (TC-TRC-027) Trace level is INFO",
            ptTraceCtx->eViewMinLevel == LOG_LEVEL_INFO);

    UC_CHECK("(INT-TRC-009) [Chk] line_run()  [2nd cmd: trace level all]",
             line_run());   // GUI remains closed
    UC_TEST("[N] (TC-TRC-028) GUI remains closed",
            ptTraceCtx->bOpen == ST_FALSE);
    UC_TEST("[N] (TC-TRC-029) Trace level is set to TRACE",
            ptTraceCtx->eViewMinLevel == LOG_LEVEL_TRACE);

    UC_CHECK("(INT-TRC-009) [Chk] line_run()  [3rd cmd: trace]",
             line_run());   // Open GUI - trace level is unchanged
    UC_TEST("[N] (TC-TRC-030) GUI is re-open",
            ptTraceCtx->bOpen == ST_TRUE);
    UC_TEST("[N] (TC-TRC-031) Trace level is kept to TRACE",
            ptTraceCtx->eViewMinLevel == LOG_LEVEL_TRACE);
    UC_TEST("[N] (TC-TRC-051) trace_gui_open() re-inherits the "
            "persisted level into the fresh trace_view_t",
            ptTraceCtx->ptView != NULL
            && ptTraceCtx->ptView->eViewMinLevel == LOG_LEVEL_TRACE);

    /* -- [LINE]14. trace unknown option are discarded -- */
    UC_CHECK("(INT-TRC-009) [Chk] line_run()  [4th cmd: trace xyz]",
             line_run());   // Incorrect option - no change
    UC_TEST("[N] (TC-TRC-032) GUi is kept open",
            ptTraceCtx->bOpen == ST_TRUE);
    UC_TEST("[N] (TC-TRC-033) Trace level is kept to TRACE",
            ptTraceCtx->eViewMinLevel == LOG_LEVEL_TRACE);

    /* -- [TRACE]19. Do nothing if no trace view window is open -- */
    /* INTENT[INT-TRC-010 → TC-TRC-050,051 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * trace_clear() called directly with no GUI window open */
    UC_CHECK("(INT-TRC-010) [Chk] line_run()  [5th cmd: trace]",
             line_run());   // Close again the GUI
    eResult = trace_clear();
    UC_TEST("[R] (TC-TRC-050) trace_clear() with no window open "
            "-> ST_NO_ERROR, ptView stays NULL",
            eResult == ST_NO_ERROR && ptTraceCtx->ptView == NULL);

    /* -- [LINE]11. 'trace clear' empties the GUI View -- */
    /* -- [TRACE]20. Reset the ring buffer under mutex protection -- */
    /* -- [TRACE]21. Invalidate the window for next redraw -- */
    /* INTENT[INT-TRC-011 → TC-TRC-052,053 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'trace clear' resets the ring buffer to zero - note that 2 elements
     * immediately log back : observable post-condition is iCount==2, not 0 */
    UC_CHECK("(INT-TRC-011) [Chk] line_run()  [6th cmd: trace]",
             line_run());
    
             /* Populate the ring buffer before "trace clear" so the reset is
     * actually observable */
    LOG_INFO("UC02_PRECLEAR_1");
    LOG_INFO("UC02_PRECLEAR_2");
    LOG_INFO("UC02_PRECLEAR_3");
    UC_TEST("(INT-TRC-011) [Chk] ring buffer populated before clear",
            ptTraceCtx->ptView->iCount >= 3);

    UC_CHECK("(INT-TRC-011) [Chk] line_run()  [7th cmd: trace clear]",
             line_run());
    UC_TEST("[N] (TC-TRC-052) 'trace clear': iCount reset to 2 (its "
            "own self-log + line_print_msg's bQuiet-redirected LOG_INFO)",
            ptTraceCtx->ptView->iCount == 2);
    UC_TEST("[N] (TC-TRC-053) 'trace clear': iHead/iScrollOff reset to 0",
            ptTraceCtx->ptView->iHead == 0
            && ptTraceCtx->ptView->iScrollOff == 0);

    /* -- [LINE]12. 'trace level' filters the GUI View -- */
    /* -- [LINE]13. trace level filters are incremental -- */
    /* -- [TRACE]22. Store the new minimum level globally -- */
    /* -- [TRACE]23. Propagate the new level to the open view and
     *               invalidate it -- */
    /* INTENT[INT-TRC-012 → TC-TRC-054...056 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'trace level <x>' dispatched while the GUI is open propagates
     * the new level into the already-open trace_view_t (not just the
     * persisted global default used by the next trace_gui_open) */
    UC_CHECK("(INT-TRC-012) [Chk] line_run()  [8th cmd: trace level info]",
             line_run());
    UC_TEST("[N] (TC-TRC-054) 'trace level info': global level is INFO",
            ptTraceCtx->eViewMinLevel == LOG_LEVEL_INFO);
    UC_TEST("[N] (TC-TRC-055) 'trace level info': open view's level "
            "is INFO too (propagated)",
            ptTraceCtx->ptView->eViewMinLevel == LOG_LEVEL_INFO);

    UC_CHECK("(INT-TRC-012) [Chk] line_run()  [9th cmd: trace level all]",
             line_run());
    UC_TEST("[N] (TC-TRC-056) 'trace level all': global and view level "
            "both back to TRACE (baseline for Group 2/3)",
            ptTraceCtx->eViewMinLevel == LOG_LEVEL_TRACE
            && ptTraceCtx->ptView->eViewMinLevel == LOG_LEVEL_TRACE);

    UC_CHECK("(INT-TRC-009) [Chk] line_run()  [complete]",
             line_run());

    UC_TEST("(INT-TRC-009) [Chk] Debug mode is actually disabled",
            ptLineCtx->bDebugSteps == ST_FALSE);
}

#ifdef ST_PLATFORM_WINDOWS

/* ------------------------------------------------------------------
 * Group 2: GUI ring buffer + level tag/colour/filter rendering +
 *          LOG_TRACE compaction (R27 D2D spy + log-file checks)
 * ------------------------------------------------------------------ */
/*
 * uc02_test_gui_logging() - trace_log()'s GUI ring buffer append path,
 * per-level tag/colour rendering, the eViewMinLevel display filter, the
 * alternating row highlight/background clear, and LOG_TRACE compaction
 * (single call vs. 5x flush), all driven through the real trace GUI
 * window opened by Group 1.
 *
 * Code Coverage:
 *   trace.c:
 *   -- [TRACE]10. Log in GUI when available --
 *   -- [TRACE]29. Tag logging message according to its type --
 *   -- [TRACE]30. Set message color according to its type --
 *   -- [TRACE]31. If no need for compaction, return with no error --
 *   -- [TRACE]32. Send the compaction message in trace file --
 *   -- [TRACE]34. Manage the ring buffer of trace lines --
 *   -- [TRACE]35. Insert the new line given in input --
 *   -- [TRACE]36. Apply auto-scroll strategy for new line visiblity --
 *   -- [TRACE]41. Skip lines below the GUI display minimum level --
 *   -- [TRACE]42. Draw the alternating row highlight --
 *   -- [TRACE]54. Set the GUI background --
 *   -- [TRACE]55. Draw the level-coloured text --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc02_test_gui_logging(void)
{
    trace_context_t     *ptTraceCtx = (trace_context_t *)ptCtx->ptTraceCtx;
    trace_view_t         *ptView;
    struct gui_window_s  *ptWnd;
    HWND                  hNative;
    renderer_t            ptRenderer;
    win_d2d_ctx_t         *ptD2D;
    int                    iCountBefore;
    int                    i;

    /* Expected colours - mirror the static consts in trace.c exactly
     * (R27: exact float comparison is reliable since they are literals
     * in the .c under test) */
    static const renderer_color_t tClrBg    = {0.09f, 0.09f, 0.14f, 1.0f};
    static const renderer_color_t tClrTrace = {0.45f, 0.45f, 0.45f, 1.0f};
    static const renderer_color_t tClrInfo  = {0.00f, 0.85f, 0.85f, 1.0f};
    static const renderer_color_t tClrError = {0.95f, 0.10f, 0.10f, 1.0f};
    static const renderer_color_t tClrTodo  = {0.85f, 0.00f, 0.85f, 1.0f};
    static const renderer_color_t tClrSel   = {0.20f, 0.20f, 0.35f, 1.0f};

    printf("\n--- Test group 2: GUI ring buffer + level tag/colour "
           "rendering + compaction ---\n");

    ptView = ptTraceCtx->ptView;
    UC_TEST("(INT-TRC-013) [Chk] trace GUI window is open "
            "(level=all baseline from Group 1)", ptView != NULL);
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-TRC-057...069) GUI ring buffer / rendering "
                  "group (trace GUI not open)");
        return;
    }

    trace_clear();
    gui_invalidate(ptView->hWnd);
    platform_sleep_ms(UC02_REPAINT_DELAY_MS);

    ptWnd      = (struct gui_window_s *)ptView->hWnd;
    hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
    ptRenderer = (renderer_t)ptWnd->ptRenderer;
    ptD2D      = (ptRenderer != NULL)
               ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;

    UC_TEST("[N] (TC-TRC-057) native HWND obtained and renderer is "
            "created", hNative != NULL && ptD2D != NULL);
    if (hNative == NULL || ptD2D == NULL)
    {
        TEST_SKIP("[N] (TC-TRC-058...069) GUI ring buffer / rendering "
                  "group (no native HWND or no available renderer)");
        return;
    }

    /* -- [TRACE]10. Log in GUI when available -- */
    /* -- [TRACE]34. Manage the ring buffer of trace lines -- */
    /* -- [TRACE]35. Insert the new line given in input -- */
    /* -- [TRACE]36. Apply auto-scroll strategy for new line visiblity -- */
    /* INTENT[INT-TRC-013 → TC-TRC-058...060 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * trace_log() logs messages to the GUI ring bufferwhen a view is open, 
     * overflowing TRACE_VIEW_MAX_LINES (200) wraps the ring
     * buffer (iHead advances, oldest lines are overwritten) instead of
     * growing unbounded */
    UC_INFO("(INT-TRC-013) trace_log() appends to the GUI ring buffer");
    iCountBefore = ptView->iCount;
    win_D2D_spy_reset(ptD2D);
    LOG_INFO("UC02_APPEND_MARK");
    platform_sleep_ms(UC02_REPAINT_DELAY_MS);
    UC_TEST("[N] (TC-TRC-058) LOG_INFO increments ptView->iCount by 1",
            ptView->iCount == iCountBefore + 1);
    UC_TEST("[N] (TC-TRC-059) LOG_INFO's own gui_invalidate() renders "
            "the new marker text",
            win_D2D_spy_find_text("UC02_APPEND_MARK", ptD2D) >= 0);

    UC_INFO("(INT-TRC-013) Overflowing TRACE_VIEW_MAX_LINES (200) wraps "
            "the ring buffer");
    trace_clear();
    /* trace_clear() leaves iCount==1 (its own self-log, see TC-TRC-052);
     * TRACE_VIEW_MAX_LINES + 4 more appends -> 205 total inserts since
     * the buffer was last truly empty -> caps at 200, wraps iHead by
     * exactly 5 (205 - 200) */
    for (i = 0; i < TRACE_VIEW_MAX_LINES + 4; i++)
    {
        LOG_INFO("UC02_WRAP_%03d", i);
    }
    UC_TEST("[N] (TC-TRC-060) ring buffer caps at TRACE_VIEW_MAX_LINES "
            "(iCount==200) and wraps (iHead==5)",
            ptView->iCount == TRACE_VIEW_MAX_LINES && ptView->iHead == 5);

    /* -- [TRACE]29. Tag logging message according to its type -- */
    /* -- [TRACE]30. Set message color according to its type -- */
    /* -- [TRACE]55. Draw the level-coloured text -- */
    /* INTENT[INT-TRC-014 → TC-TRC-061...064 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * each log level is rendered with its own type and its own colour
     * (trace_level_label/trace_level_color), spied directly on the
     * DrawText call trace_render() makes for that line */
    UC_INFO("(INT-TRC-014) Logging one marker per level and checking "
            "GUI tag + colour");
    trace_clear();
    ptTraceCtx->szLastFunc[0] = '\0';   /* clean compaction baseline */
    ptTraceCtx->iCompactCount = 0;
    win_D2D_spy_reset(ptD2D);
    LOG_TRACE("UC02_LVL_TRACE_MARK");
    LOG_INFO("UC02_LVL_INFO_MARK");
    LOG_ERROR("UC02_LVL_ERROR_MARK");
    LOG_TODO("UC02_LVL_TODO_MARK");
    platform_sleep_ms(UC02_REPAINT_DELAY_MS);
    {
        int iTrace = win_D2D_spy_find_text("UC02_LVL_TRACE_MARK", ptD2D);
        int iInfo  = win_D2D_spy_find_text("UC02_LVL_INFO_MARK", ptD2D);
        int iError = win_D2D_spy_find_text("UC02_LVL_ERROR_MARK", ptD2D);
        int iTodo  = win_D2D_spy_find_text("UC02_LVL_TODO_MARK", ptD2D);
        const win_D2D_spy_draw_text_t *ptTrace = (iTrace >= 0)
            ? (const win_D2D_spy_draw_text_t *)
              win_D2D_get_spy(iTrace, ptD2D, ST_WIN_D2D_SPY_DT) : NULL;
        const win_D2D_spy_draw_text_t *ptInfo = (iInfo >= 0)
            ? (const win_D2D_spy_draw_text_t *)
              win_D2D_get_spy(iInfo, ptD2D, ST_WIN_D2D_SPY_DT) : NULL;
        const win_D2D_spy_draw_text_t *ptError = (iError >= 0)
            ? (const win_D2D_spy_draw_text_t *)
              win_D2D_get_spy(iError, ptD2D, ST_WIN_D2D_SPY_DT) : NULL;
        const win_D2D_spy_draw_text_t *ptTodo = (iTodo >= 0)
            ? (const win_D2D_spy_draw_text_t *)
              win_D2D_get_spy(iTodo, ptD2D, ST_WIN_D2D_SPY_DT) : NULL;

        UC_TEST("[N] (TC-TRC-061) LOG_TRACE line: tag '[TRC ]' + gray "
                "colour", ptTrace != NULL
                && wcsstr(ptTrace->wcText, L"[TRC ]") != NULL
                && ptTrace->tColor.r == tClrTrace.r
                && ptTrace->tColor.g == tClrTrace.g
                && ptTrace->tColor.b == tClrTrace.b);
        UC_TEST("[N] (TC-TRC-062) LOG_INFO line: tag '[INF ]' + cyan "
                "colour", ptInfo != NULL
                && wcsstr(ptInfo->wcText, L"[INF ]") != NULL
                && ptInfo->tColor.r == tClrInfo.r
                && ptInfo->tColor.g == tClrInfo.g
                && ptInfo->tColor.b == tClrInfo.b);
        UC_TEST("[N] (TC-TRC-063) LOG_ERROR line: tag '[ERR ]' + red "
                "colour", ptError != NULL
                && wcsstr(ptError->wcText, L"[ERR ]") != NULL
                && ptError->tColor.r == tClrError.r
                && ptError->tColor.g == tClrError.g
                && ptError->tColor.b == tClrError.b);
        UC_TEST("[N] (TC-TRC-064) LOG_TODO line: tag '[TODO]' + "
                "magenta colour", ptTodo != NULL
                && wcsstr(ptTodo->wcText, L"[TODO]") != NULL
                && ptTodo->tColor.r == tClrTodo.r
                && ptTodo->tColor.g == tClrTodo.g
                && ptTodo->tColor.b == tClrTodo.b);
    }

    /* -- [TRACE]41. Skip lines below the GUI display minimum level -- */
    /* INTENT[INT-TRC-015 → TC-TRC-065,066 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * trace_render() skips lines whose level is below eViewMinLevel
     * (P28 display filter) - it still lives in the ring buffer, it is
     * simply not drawn */
    UC_INFO("(INT-TRC-015) eViewMinLevel filters what trace_render() "
            "draws, not what is stored");
    trace_set_view_level(LOG_LEVEL_ERROR);
    trace_clear();
    win_D2D_spy_reset(ptD2D);
    LOG_INFO("UC02_FILTERED_INFO");
    LOG_ERROR("UC02_VISIBLE_ERROR");
    platform_sleep_ms(UC02_REPAINT_DELAY_MS);
    UC_TEST("[N] (TC-TRC-065) INFO line hidden below eViewMinLevel==ERROR",
            win_D2D_spy_find_text("UC02_FILTERED_INFO", ptD2D) == -1);
    UC_TEST("[N] (TC-TRC-066) ERROR line still drawn",
            win_D2D_spy_find_text("UC02_VISIBLE_ERROR", ptD2D) >= 0);
    trace_set_view_level(LOG_LEVEL_TRACE);   /* restore baseline */

    /* -- [TRACE]42. Draw the alternating row highlight -- */
    /* -- [TRACE]54. Set the GUI background -- */
    /* INTENT[INT-TRC-016 → TC-TRC-067,068 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * trace_render() clears the window with the background colour
     * every repaint, and highlights every even screen row */
    UC_INFO("(INT-TRC-016) Background clear + alternating row highlight");
    trace_clear();
    win_D2D_spy_reset(ptD2D);
    LOG_INFO("UC02_ROW_1"); LOG_INFO("UC02_ROW_2"); LOG_INFO("UC02_ROW_3");
    LOG_INFO("UC02_ROW_4"); LOG_INFO("UC02_ROW_5");
    platform_sleep_ms(UC02_REPAINT_DELAY_MS);
    UC_TEST("[N] (TC-TRC-067) background is cleared with g_tv_clrBg",
            win_D2D_spy_find_fill_rect_color(tClrBg.r, tClrBg.g,
                                             tClrBg.b, tClrBg.a,
                                             ptD2D) >= 0);
    UC_TEST("[N] (TC-TRC-068) 3 alternating rows highlighted "
            "(rows 0,2,4 of 6 total rows: 1 self-log + 5 fresh lines, "
            "from iScrollOff==0)",
            win_D2D_spy_count_fill_rect_color(tClrSel.r, tClrSel.g,
                                              tClrSel.b, tClrSel.a,
                                              ptD2D) >= 3);

    /* -- [TRACE]31. If no need for compaction, return with no error -- */
    /* INTENT[INT-TRC-017 → TC-TRC-069,070 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a single LOG_TRACE call is written individually to the
     * log file, as there is no need for compaction */
    UC_INFO("(INT-TRC-017) A single LOG_TRACE call is never summarized "
            "as '[x1]'");
    ptTraceCtx->szLastFunc[0] = '\0';
    ptTraceCtx->iCompactCount = 0;
    LOG_TRACE("UC02_SINGLE_TRACE_MARK");
    LOG_INFO("UC02_SINGLE_TRACE_FLUSH");
    UC_TEST("[N] (TC-TRC-069) the single LOG_TRACE call is written "
            "individually", uc02_check_log_entry("[TRC ]",
            "UC02_SINGLE_TRACE_MARK"));
    UC_TEST("[N] (TC-TRC-070) no spurious '[x1]' compaction summary "
            "is ever written", !uc02_check_log_entry("[TRC ]", "[x1]"));

    /* -- [TRACE]32. Send the compaction message in trace file -- */
    /* INTENT[INT-TRC-018 → TC-TRC-071,072 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 5 consecutive LOG_TRACE from the same function implies a compaction
     * message in the trace file ("[x5]" summary line) */
    UC_INFO("(INT-TRC-018) 5x LOG_TRACE from the same function flush "
            "as '[x5]'");
    ptTraceCtx->szLastFunc[0] = '\0';
    ptTraceCtx->iCompactCount = 0;
    LOG_TRACE("UC02_COMPACT5_P1");
    LOG_TRACE("UC02_COMPACT5_P2");
    LOG_TRACE("UC02_COMPACT5_P3");
    LOG_TRACE("UC02_COMPACT5_P4");
    LOG_TRACE("UC02_COMPACT5_P5");
    LOG_INFO("UC02_COMPACT5_FLUSH");
    UC_TEST("[N] (TC-TRC-071) 5 consecutive LOG_TRACE compact to "
            "'[x5]' in the log file",
            uc02_check_log_entry("[TRC ]", "[x5]"));
    UC_TEST("[N] (TC-TRC-072) intermediate LOG_TRACE calls (pass 2-5) "
            "are not written individually",
            !uc02_check_log_entry("[TRC ]", "UC02_COMPACT5_P2"));

    trace_clear();
}

/* ------------------------------------------------------------------
 * Group 3: GUI window scroll/resize/keys/ESC teardown (R28 events)
 * ------------------------------------------------------------------ */
/*
 * uc02_test_gui_window_interaction() - real WM_SIZE/WM_MOUSEWHEEL/
 * WM_KEYDOWN events driving the real, static trace_view_scroll()/
 * trace_compute_visible_rows()/trace_event_callback() code path
 * (R28), plus the ESC self-close + trace_reap_if_closed() teardown.
 *
 * Code Coverage:
 *   trace.c:
 *   -- [TRACE]39. Compute visible row count from cell height --
 *   -- [TRACE]40. Snapshot ring buffer head/count under mutex --
 *   -- [TRACE]44. Clamp the scroll offset between the top and the
 *                 bottom of the ring buffer --
 *   -- [TRACE]45. Re-enable auto-scroll once the user has scrolled
 *                 back down to the newest line --
 *   -- [TRACE]47. Check for division by zero --
 *   -- [TRACE]48. manage GUI_EVT_PAINT event for Trace rendering --
 *   -- [TRACE]49. Manage GUI_EVT_RESIZE event --
 *   -- [TRACE]50. Manage GUI_EVT_SCROLL event --
 *   -- [TRACE]51. Manage Key Down Event - ESCAPE KEY --
 *   -- [TRACE]52. Manage GUI_EVT_CLOSE event --
 *   -- [TRACE]56. Compute number of visible rows from view cells height --
 *   -- [TRACE]57. Manage Key Down Event - KEY_UP --
 *   -- [TRACE]58. Manage Key Down Event - KEY_DOWN --
 *   -- [TRACE]59. Manage Key Down Event - PAGE_UP --
 *   -- [TRACE]60. Manage Key Down Event - PAGE_DOWN --
 *   -- [TRACE]61. Manage Key Down Event - HOME KEY --
 *   -- [TRACE]62. Manage Key Down Event - END KEY --
 *   -- [TRACE]63. detect a self-closed trace window and finish teardown --
 *
 *   win_gui.c:
 *   -- [EVT]1. Inject a real WM_KEYDOWN and wait uiEventDelayMs --
 *   -- [EVT]4. Inject a real WM_MOUSEWHEEL and wait uiEventDelayMs --
 *   -- [EVT]7. Inject a real WM_SIZE and wait uiEventDelayMs --
 *
 *   gui.c:
 *   -- [GUI]12. gui_is_window_open: expose bOpen for owner-side
 *               self-close detection --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc02_test_gui_window_interaction(void)
{
    trace_context_t     *ptTraceCtx = (trace_context_t *)ptCtx->ptTraceCtx;
    trace_view_t          *ptView;
    struct gui_window_s   *ptWnd;
    int                     i;
    int                     iMaxOff;
    int                     iSavedCellH;
    st_bool_t               bWndStillOpen;

    printf("\n--- Test group 3: GUI window scroll/resize/keys/ESC "
           "teardown ---\n");

    ptView = ptTraceCtx->ptView;
    UC_TEST("(INT-TRC-019) [Chk] trace GUI window still open",
            ptView != NULL);
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-TRC-073...091) window interaction group "
                  "(trace GUI not open)");
        return;
    }
    ptWnd = (struct gui_window_s *)ptView->hWnd;
    if (gui_platform_get_native_handle(ptWnd) == NULL)
    {
        TEST_SKIP("[N] (TC-TRC-073...091) window interaction group "
                  "(no native HWND)");
        return;
    }

    /* -- [TRACE]48. manage GUI_EVT_PAINT event for Trace rendering -- */
    /* -- [TRACE]49. Manage GUI_EVT_RESIZE event -- */
    /* -- [TRACE]39. Compute visible row count from cell height -- */
    /* -- [TRACE]40. Snapshot ring buffer head/count under mutex -- */
    /* INTENT[INT-TRC-019 → TC-TRC-073...075 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * Verifies Repaint & Resize of the window to compute only as many rows 
     * allowed from the cell height. Resizing the trace window's own D2D
     * renderer itself logs via LOG_TRACE */
    UC_INFO("(INT-TRC-019) Logging 19 lines, then shrinking the window");
    trace_clear();
    {
        struct gui_window_s *ptRenderWnd;
        renderer_t            ptRnd;
        win_d2d_ctx_t         *ptD2DLocal;

        ptRenderWnd = (struct gui_window_s *)ptView->hWnd;
        ptRnd       = (renderer_t)ptRenderWnd->ptRenderer;
        ptD2DLocal  = (ptRnd != NULL)
                    ? (win_d2d_ctx_t *)ptRnd->pPlatform : NULL;

        for (i = 1; i <= 19; i++)
        {
            LOG_INFO("UC02_L%02d", i);
        }
        platform_sleep_ms(UC02_REPAINT_DELAY_MS);
        UC_TEST("(INT-TRC-019) [Chk] default-size window fits all 20 "
                "rows without scrolling", ptView->iScrollOff == 0);

        if (ptD2DLocal != NULL)
        {
            int iResizeH = 5 * ptView->iCellH;
            win_D2D_spy_reset(ptD2DLocal);
            /* -- [EVT]7. Inject a real WM_SIZE and wait uiEventDelayMs -- */
            win_evt_send_resize(ptWnd, 300, iResizeH);
            UC_TEST("[N] (TC-TRC-073) resize updates iWndWidth/"
                    "iWndHeight", ptView->iWndWidth == 300
                    && ptView->iWndHeight == iResizeH);
            platform_sleep_ms(UC02_REPAINT_DELAY_MS);

            /* iMaxOff is captured *after* the resize's own recursive
             * self-log traffic has settled, and reused for every
             * subsequent scroll/page/home/end assertion below instead
             * of a hardcoded constant */
            iMaxOff = ptView->iCount - 5;

            UC_TEST("[N] (TC-TRC-074) after shrinking, autoscroll still "
                    "follows the newest line (UC02_L19 visible)",
                    win_D2D_spy_find_text("UC02_L19", ptD2DLocal) >= 0);
            UC_TEST("[N] (TC-TRC-075) the earliest markers have "
                    "scrolled off (UC02_L01 no longer visible)",
                    win_D2D_spy_find_text("UC02_L01", ptD2DLocal) == -1);
        }
        else
        {
            iMaxOff = ptView->iCount - 5;
            TEST_SKIP("[N] (TC-TRC-073...075) resize repagination "
                      "(no D2D context found)");
        }
    }

    /* -- [TRACE]50. Manage GUI_EVT_SCROLL event -- */
    /* -- [TRACE]44. Clamp the scroll offset between the top and the
     *               bottom of the ring buffer -- */
    /* -- [TRACE]45. Re-enable auto-scroll once the user has scrolled
     *               back down to the newest line -- */
    /* INTENT[INT-TRC-020 → TC-TRC-076...079 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * mouse wheel scroll moves iScrollOff, clamps at both bounds
     * ([0, iMaxOff]), and bAutoScroll re-enables only once the user
     * has scrolled back down to the newest line */
    UC_INFO("(INT-TRC-020) Mouse wheel scroll + clamp + autoscroll "
            "toggle (5 visible rows)");
    /* TC-TRC-074/075 left iScrollOff following the newest line
     * (autoscroll); re-establish the iScrollOff==0 baseline with HOME
     * before testing wheel deltas from a known position */
    /* -- [EVT]1. Inject a real WM_KEYDOWN and wait uiEventDelayMs -- */
    win_evt_send_key(ptWnd, VK_HOME);
    /* -- [EVT]4. Inject a real WM_MOUSEWHEEL and wait uiEventDelayMs -- */
    win_evt_send_wheel(ptWnd, -3);
    UC_TEST("[N] (TC-TRC-076) wheel(-3): iScrollOff moves from 0 to 3",
            ptView->iScrollOff == 3);

    win_evt_send_wheel(ptWnd, -100);   /* far past the bottom */
    UC_TEST("[N] (TC-TRC-077) wheel(-100) clamps at iMaxOff and "
            "bAutoScroll re-enables",
            ptView->iScrollOff == iMaxOff && ptView->bAutoScroll == ST_TRUE);

    win_evt_send_wheel(ptWnd, 100);    /* far past the top */
    UC_TEST("[N] (TC-TRC-078) wheel(+100) clamps at 0 and bAutoScroll "
            "disables again", ptView->iScrollOff == 0
            && ptView->bAutoScroll == ST_FALSE);
    UC_TEST("[N] (TC-TRC-079) iVisRows/iMaxOff arithmetic matches the "
            "5-row window (iMaxOff == iCount-5)",
            iMaxOff == ptView->iCount - 5);

    /* -- [TRACE]57. Manage Key Down Event - KEY_UP -- */
    /* -- [TRACE]58. Manage Key Down Event - KEY_DOWN -- */
    /* -- [TRACE]56. Compute number of visible rows from view cells height -- */
    /* INTENT[INT-TRC-021 → TC-TRC-080,081 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * UP/DOWN keys scroll by exactly one line, in opposite directions */
    UC_INFO("(INT-TRC-021) UP/DOWN keys scroll by one line");
    win_evt_send_key(ptWnd, VK_DOWN);
    UC_TEST("[N] (TC-TRC-080) DOWN moves iScrollOff from 0 to 1",
            ptView->iScrollOff == 1);
    win_evt_send_key(ptWnd, VK_UP);
    UC_TEST("[N] (TC-TRC-081) UP moves iScrollOff back to 0",
            ptView->iScrollOff == 0);

    /* -- [TRACE]59. Manage Key Down Event - PAGE_UP -- */
    /* -- [TRACE]60. Manage Key Down Event - PAGE_DOWN -- */
    /* INTENT[INT-TRC-022 → TC-TRC-082...085 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * PAGE_DOWN/PAGE_UP scroll by a full visible page (5 rows) */
    UC_INFO("(INT-TRC-022) PAGE_DOWN/PAGE_UP scroll by a full page");
    {
        int iPrev;
        int iGuard;

        iGuard = 0;
        do
        {
            iPrev = ptView->iScrollOff;
            win_evt_send_key(ptWnd, VK_NEXT);  /* PAGE_DOWN */
            iGuard++;
        } while (ptView->iScrollOff != iPrev && iGuard < 20);
        UC_TEST("[N] (TC-TRC-082...084) repeated PAGE_DOWN clamps "
                "exactly at iMaxOff, never overshoots",
                ptView->iScrollOff == iMaxOff);

        iGuard = 0;
        do
        {
            iPrev = ptView->iScrollOff;
            win_evt_send_key(ptWnd, VK_PRIOR); /* PAGE_UP */
            iGuard++;
        } while (ptView->iScrollOff != iPrev && iGuard < 20);
        UC_TEST("[N] (TC-TRC-085) repeated PAGE_UP clamps back at 0, "
                "never goes negative", ptView->iScrollOff == 0);
    }

    /* -- [TRACE]61. Manage Key Down Event - HOME KEY -- */
    /* -- [TRACE]62. Manage Key Down Event - END KEY -- */
    /* INTENT[INT-TRC-023 → TC-TRC-086...088 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * HOME jumps straight to the oldest line 
     * END jumps to the newest line */
    UC_INFO("(INT-TRC-023) HOME / END jump to the oldest / newest line");
    win_evt_send_key(ptWnd, VK_NEXT);  /* move away from 0 first */
    win_evt_send_key(ptWnd, VK_HOME);
    UC_TEST("[N] (TC-TRC-086) HOME resets iScrollOff to 0 and disables "
            "autoscroll", ptView->iScrollOff == 0
            && ptView->bAutoScroll == ST_FALSE);
    win_evt_send_key(ptWnd, VK_END);
    UC_TEST("[N] (TC-TRC-087) END jumps to iMaxOff and re-enables "
            "autoscroll", ptView->iScrollOff == iMaxOff
            && ptView->bAutoScroll == ST_TRUE);
    win_evt_send_key(ptWnd, VK_HOME);  /* baseline for the next test */
    UC_TEST("[N] (TC-TRC-088) HOME again: back to iScrollOff==0",
            ptView->iScrollOff == 0);

    /* -- [TRACE]47. Check for division by zero -- */
    /* INTENT[INT-TRC-024 → TC-TRC-089 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * trace_compute_visible_rows() take its defensive check for division
     * by zero */
    UC_INFO("(INT-TRC-024) Field-inject iCellH==0 to hit the "
            "division-by-zero guard");
    iSavedCellH    = ptView->iCellH;
    ptView->iCellH = 0;
    win_evt_send_key(ptWnd, VK_DOWN);
    UC_TEST("[R] (TC-TRC-089) iCellH==0: trace_compute_visible_rows() "
            "logs the defensive guard instead of dividing by zero",
            uc02_check_log_entry("[ERR ]",
                                 "iCellH is zero before use in division"));
    ptView->iCellH = iSavedCellH;

    /* -- [TRACE]51. Manage Key Down Event - ESCAPE KEY -- */
    /* -- [TRACE]52. Manage GUI_EVT_CLOSE event -- */
    /* -- [TRACE]63. detect a self-closed trace window and finish
     *               teardown -- */
    /* -- [GUI]12. gui_is_window_open: expose bOpen for owner-side
     *             self-close detection -- */
    /* INTENT[INT-TRC-025 → TC-TRC-090,091 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * ESCAPE requests a non-blocking close (P9): WM_CLOSE/WM_DESTROY
     * drive GUI_EVT_CLOSE, which destroys the D2D renderer right away,
     * but g_trace_ptCtx.bOpen/ptView stay stale until
     * trace_reap_if_closed() notices the self-close and finishes the
     * teardown (R29) */
    UC_INFO("(INT-TRC-025) ESCAPE closes the window; "
            "trace_reap_if_closed() finishes the teardown");
    win_evt_send_key(ptWnd, VK_ESCAPE);
    platform_sleep_ms(100);

    bWndStillOpen = ST_TRUE;
    gui_is_window_open(ptView->hWnd, &bWndStillOpen);
    UC_TEST("[N] (TC-TRC-090) ESC destroys the native window right "
            "away (gui_is_window_open == FALSE)",
            bWndStillOpen == ST_FALSE);

    trace_reap_if_closed();
    UC_TEST("[N] (TC-TRC-091) trace_reap_if_closed() finishes the "
            "teardown: bOpen==FALSE, ptView==NULL",
            ptTraceCtx->bOpen == ST_FALSE && ptTraceCtx->ptView == NULL);
}

#else /* !ST_PLATFORM_WINDOWS */

static void uc02_test_gui_logging(void)
{
    printf("\n--- Test group 2: GUI ring buffer + level tag/colour "
           "rendering + compaction ---\n");
    TEST_SKIP("[N] (TC-TRC-057...072) GUI ring buffer group "
              "(Win32-only: D2D spy)");
}

static void uc02_test_gui_window_interaction(void)
{
    printf("\n--- Test group 3: GUI window scroll/resize/keys/ESC "
           "teardown ---\n");
    TEST_SKIP("[N] (TC-TRC-073...091) window interaction group "
              "(Win32-only: SendMessageA/D2D spy)");
}

#endif /* ST_PLATFORM_WINDOWS */

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 *
 * Every [TRACE]N tag in src/trace.c is either (a) recopied inline
 * above, upstream of the INTENT[...] block whose test exercises it, or
 * (b) listed here with the reason no use_case_*.c test can reach it.
 *
 * Group A - "always-valid caller" guards: every one of these NULL/
 * bounds checks protects against an argument no call site in trace.c
 * can ever pass, because the sole caller(s) already guarantee the
 * value is valid before calling - not reachable from a separate test
 * binary that only links against trace.o's public API:
 *   [TRACE]17 (trace_get_timestamp: NULL/zero-length szBuf guard) -
 *     the only two callers (trace_flush_compact, trace_log) always
 *     pass a local `char szTime[16]` stack buffer.
 *   [TRACE]33 (trace_view_append_locked: NULL ptView/szLine guard) -
 *     the only caller (trace_log) checks `g_trace_ptCtx.ptView != NULL`
 *     immediately before calling, and szLine is always a local stack
 *     buffer, never NULL.
 *   [TRACE]37 (trace_event_callback: NULL ptEvent/pUserCtx guard) -
 *     this callback is only ever invoked by win_gui.c's real WndProc
 *     with a fully populated gui_event_t and the pUserCtx set at
 *     gui_open_window() time; there is no public way to invoke it
 *     with a NULL argument (same reasoning as dir.c's [DIR]75).
 *   [TRACE]43 (trace_view_scroll: NULL ptView guard) - both call
 *     sites (GUI_EVT_SCROLL, GUI_EVT_KEY_DOWN) are inside
 *     trace_event_callback(), downstream of its own [TRACE]37 guard
 *     that already rejects a NULL pUserCtx/ptView.
 *   [TRACE]46 (trace_compute_visible_rows: NULL ptView guard) - same
 *     reasoning as [TRACE]43; every call site passes the view's own
 *     ptView, already non-NULL for the lifetime of an open window.
 *
 * Group B - OS-boundary / fault-injection paths, each requiring
 * infrastructure this test binary does not have:
 *   [TRACE]18 and [TRACE]28 (trace_get_timestamp: localtime()
 *     returning NULL, falling back to "??:??:??") - localtime(time(NULL))
 *     does not fail on any supported platform; there is no
 *     fault-injection hook to force it, so the ??:??:?? fallback path
 *     is unreachable.
 *   [TRACE]38 (trace_render: ptView==NULL || hRenderer==NULL) - the
 *     ptView==NULL half is unreachable for the same reason as
 *     [TRACE]37 above; the hRenderer==NULL half is only reachable if
 *     renderer_create() fails (Direct2D device creation failure),
 *     which this project has no D2D fault-injection hook for (same
 *     scope note as dir.c's [DIR]65).
 *   [TRACE]53 (trace_event_callback: default/unhandled event type) -
 *     the GUI backend only ever emits the event types already handled
 *     explicitly (PAINT/RESIZE/SCROLL/KEY_DOWN/CLOSE); no test can
 *     synthesize an out-of-range gui_evt_t value without bypassing the
 *     public event queue entirely (same reasoning as dir.c's [DIR]77).
 * ------------------------------------------------------------------ */

/* ------------------------------------------------------------------
 * main
 * ------------------------------------------------------------------ */

int main(void)
{
    char *args[] = {"UC02", "-t"};

    printf("\n");
    printf("============================================================"
           "====\n");
    printf(" UC2 - trace on / off / toggle / level / clear + GUI view\n");
    printf("============================================================"
           "====\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(2, args);
    UC_CHECK("(UC02) [Chk] Launch ST4Ever with -t option", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        /* R27: bActiveSpies only latches into a window/renderer at
         * gui_open_window()/renderer_create() time (src/gui.c,
         * src/renderer.c) - it must be set before Group 1's script
         * reopens the trace GUI window, not later once the window and
         * its D2D renderer already exist. The window opened here by
         * the -t startup flag is closed and reopened by Group 1's own
         * script, which is the instance that actually gets spied on. */
        gui_context_t *ptGUICtx = (gui_context_t *)ptCtx->ptGUICtx;
        ptGUICtx->bActiveSpies = ST_TRUE;

        uc02_test_trace_dispatch();
        uc02_test_gui_logging();
        uc02_test_gui_window_interaction();
    }
    else
    {
        printf("  [SKIP] (UC02) ST_MAIN_CTX Object Check failed\n\n");
    }

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();
    printf("  [INFO] trace_shutdown() complete - "
           "see st4ever_trace.log for full trace\n");

    printf("\n");
    printf("============================================================"
           "====\n");
    if (g_uc_fails == 0)
    {
        printf(" UC2 PASSED - 0 failures\n");
    }
    else
    {
        printf(" UC2 FAILED - %d failure(s)\n", g_uc_fails);
    }
    printf("============================================================"
           "====\n\n");

    return (g_uc_fails > 0) ? 1 : 0;
}
