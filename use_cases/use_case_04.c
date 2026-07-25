/*
 * use_case_04.c - UC4 Validation: directory tree view (dir.c) + `dir`
 *                  console command (line.c: line_cmd_dir)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-xxx-NNN → TC-xxx-NNN → REQ-xxx-NNN -> UFR-xxx-NNN]
 *
 * Migration note (2026-07-17): replaces use_case_03_3.c (UC3.3 dir_open/
 * dir_close lifecycle) and use_case_04_1.c (UC4.1 bShowHidden + UX dir
 * improvements). Everything previously marked [S]/TEST_MANUAL
 * in those two files (ASCII tree rendering, selection highlight,
 * keyboard navigation, ESC/LEFT/RIGHT/SPACE/ENTER, window focus) is
 * migrated here to real, automated [N]/[R] coverage:
 *   - R26 script-debug mode drives the real line_cmd_dir() dispatch
 *     path (console `dir`/`dir -a`/`dir --select` commands).
 *   - Real Win32 events (WM_KEYDOWN/WM_CHAR/WM_LBUTTONDOWN/WM_MOUSEWHEEL,
 *     sent via SendMessageA to the real HWND obtained through
 *     gui_platform_get_native_handle()) drive the real, static
 *     dir_handle_key()/dir_handle_click()/dir_handle_scroll() code path
 *     - the same technique R26 uses for console dispatch, applied here
 *     to GUI event dispatch since dir_event_callback() is only ever
 *     invoked from the real WndProc.
 *   - R27 D2D spies replace the old TEST_MANUAL visual checks: text
 *     content of the ".." / directory / file rows and the fill-rect
 *     colour of each of the three selection layers (P11 green, P14
 *     purple, cursor blue) are asserted directly.
 *   - CTRL+SPACE (P14/P60) and ALT+LEFT/RIGHT (P10) are modifier-gated
 *     branches: dir_handle_key() reads the *real* OS modifier state via
 *     GetKeyState(), which SendMessageA cannot fake. These two cases use
 *     keybd_event() to inject a genuine, brief CTRL/ALT press bracketing
 *     the SendMessageA call - the standard Win32 UI-automation technique.
 *     This requires the test window to hold real OS focus, which
 *     dir_open() already guarantees (P16: SetForegroundWindow/SetFocus).
 *
 * TEST MATRIX - UC4:
 *   [N] Nominal    : 94 tests - dir_open/dir_close lifecycle (incl. the
 *                    szPath="" -> cwd resolution), bShowHidden filter,
 *                    real console dispatch (dir/-a/--select/--unselect),
 *                    real keyboard/mouse navigation and selection
 *                    (incl. P70 SPACE toggle-deselect), 'H'/'h' expansion
 *                    + cursor persistence (P22-style, fixed 2026-07-18),
 *                    D2D spy verification of rendered rows and selection
 *                    layers, real resize+scroll pagination against a
 *                    dedicated 14-file fixture (testdata_scroll),
 *                    multi-selection removal via a repeated CTRL+SPACE,
 *                    ASCII prefix connectors, window title (R18),
 *                    keyboard scroll-follow + PAGE_UP/PAGE_DOWN
 *   [R] Robustness :  8 tests - NULL pptView, bIsLineRunning==ST_FALSE,
 *                    dir_close idempotency, non-existent path (empty
 *                    tree)
 *   [S] Skipped    :  0 tests - all former manual checks now automated
 *                    (R26/R27)
 *
 * Test groups:
 *   Group 1: dir_open / dir_close lifecycle (nominal + robustness)
 *   Group 2: bShowHidden filter (P15 / dir -a)
 *   Group 3: real console dispatch via line_cmd_dir() (R26 script debug)
 *   Group 4: real window keyboard/mouse interaction + D2D spy (R27)
 *
 * Exit code: 0 = all tests passed, 1 = one or more failures.
 */

#include "use_cases.h"
#include "io.h"

#ifdef ST_PLATFORM_WINDOWS
#include "../win/win.h"
#endif

int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

/* Small, fixed fixture reused by every group in this file:
 *   visible.txt      (file)
 *   visible_dir/     (empty directory)
 *   .hidden_file     (hidden by '.' prefix filter)
 *   .hidden_dir/     (hidden directory by '.' prefix filter)
 */
#define UC04_TESTDATA   "./use_cases/UC04_1/testdata"
#define UC04_DUMMY_FILE "./use_cases/UC04_1/testdata/visible_dir/dummy.file"

/* Wider fixture used only by the resize+scroll pagination test
 * (INT-DIR-021): 14 flat files, zero-padded so lexical order matches
 * numeric order. Small enough to fit the default-size dir view
 * untouched (no scroll), but too many to fit once the window is
 * resized down to a handful of visible rows. */
#define UC04_TESTDATA_SCROLL "./use_cases/UC04_1/testdata_scroll"
#define UC04_SCROLL_FILE_COUNT 14

#define WIN_REPAINT_DELAY_MS    20

/* ------------------------------------------------------------------
 * Group 1: dir_open / dir_close lifecycle
 * ------------------------------------------------------------------ */

/*
 * uc04_test_lifecycle() - dir_open/dir_close nominal + robustness
 *
 * Code Coverage:
 *   dir.c:
 *   -- [DIR]1. dir_open rejects NULL pptView --
 *   -- [DIR]2. dir_open requires an initialized line context (bIsLineRunning) --
 *   -- [DIR]3. dir_open resolves the root path to cwd when szPath is empty --
 *   -- [DIR]4. dir_open loads the root's children honoring bShowHidden --
 *   -- [DIR]5. dir_open opens the GUI window and returns the populated view --
 *   -- [DIR]6. dir_close rejects NULL pptView --
 *   -- [DIR]7. dir_close is idempotent when *pptView is already NULL --
 *   -- [DIR]8. dir_close releases the window, tree and flat list --
 *   -- [DIR]42. dir_open allocates & populates the GUI dir_view_t structure --
 *   -- [DIR]43. dir_open allocates & populates a flat list of entries --
 *   -- [DIR]44. dir_open allocates and populates the root node --
 *   -- [DIR]45. Free a node tree, including its children recursively --
 *   -- [DIR]49. Access denied or empty entries leaves the GUI empty --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc04_test_lifecycle(void)
{
    dir_view_t     *ptView;
    dir_view_t     *ptNull;
    line_context_t *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    st_error_t      eResult;
    char            szCwd[ST_MAX_PATH];
    dir_context_t  *ptCtx;

    printf("\n--- Test group 1: dir_open / dir_close lifecycle ---\n");

    /* -- [DIR]4. dir_open loads the root's children honoring bShowHidden -- */
    /* -- [DIR]5. dir_open opens the GUI window and returns the populated view -- */
    /* -- [DIR]42. dir_open allocates & populates the GUI dir_view_t structure -- */
    /* -- [DIR]43. dir_open allocates & populates a flat list of entries -- */
    /* -- [DIR]44. dir_open allocates and populates the root node -- */
    /* INTENT[INT-DIR-001 → TC-DIR-001...004/TC-DIR-102 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * dir_open() on a valid path opens a real GUI window, loads the
     * root's children and returns a populated, non-NULL view - which
     * requires the dir_view_t, flat list and root node allocations to
     * all have succeeded */
    ptView = NULL;
    ptCtx  = (dir_context_t*)dir_open(UC04_TESTDATA, ptLineCtx->bRunning, 
                                                            ST_TRUE, &ptView);
    UC_CHECK("(INT-DIR-001) [Chk] Opening the 'dir' GUI on UC04_1 folder,"
            "with hidden files visible", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_DIR_CTX);
    if (gIsObject) 
    {
        UC_TEST("[N] (TC-DIR-001) dir_open(valid path) -> 1 open view", 
                (ptCtx->uiNbViewOpen == 1)); 
    } else printf("  [SKIP] (TC-DIR-001) ST_DIR_CTX Object Check failed\n\n");
    
    UC_TEST("[N] (TC-DIR-002) dir_open: *pptView != NULL", ptView != NULL);

    if (ptView != NULL)
    {
        UC_TEST("[N] (TC-DIR-003) dir_open: ptRoot != NULL and "
                "szRootPath not empty",
                ptView->ptRoot != NULL && ptView->szRootPath[0] != '\0');
        UC_TEST("[N] (TC-DIR-004) dir_open: iFlatCount == 4 "
                "(visible & hidden folders and files)",
                ptView->iFlatCount == 4);
        UC_TEST("[N] (TC-DIR-102) Check memory bytes allocated by the nodes",
                ptCtx->uiAllocObjs[ST_DIR_NODE_T] == (sizeof(dir_node_t) * 5));

        /* -- [DIR]8. dir_close releases the window, tree and flat list -- */
        /* -- [DIR]45. Free a node tree, including its children recursively -- */
        /* INTENT[INT-DIR-002 → TC-DIR-005/103 → REQ-xxx-yyy → UFR-xxx-yyy]:
         * dir_close() releases the window and sets the pointer to NULL,
         * recursively freeing every dir_node_t in the tree along the way */
        ptCtx  = (dir_context_t*)dir_close(&ptView);
        UC_CHECK("(INT-DIR-002) [Chk] Closing the previously open 'dir' GUI", 
                                                                (st_u64_t)ptCtx);
        UC_CHECK_OBJ(ptCtx, ST_DIR_CTX);
        if (gIsObject) 
        {
                UC_TEST("[N] (TC-DIR-005) dir_close(valid path) -> 0 open view", 
                (ptCtx->uiNbViewOpen == 0) && ptView == NULL);
                UC_TEST("[N] (TC-DIR-103) Check memory bytes freed when closing",
                ptCtx->uiFreeObjs[ST_DIR_NODE_T] == (sizeof(dir_node_t) * 5));
                
        } else printf("  [SKIP] (TC-DIR-005) ST_DIR_CTX Object Check failed\n\n");
    
    }
    else
    {
        TEST_SKIP("[N] (TC-DIR-003...004) dir_open: ptRoot/iFlatCount (open failed)");
        TEST_SKIP("[N] (TC-DIR-005) dir_close(valid view) (open failed)");
    }

    /* -- [DIR]5. dir_open opens the GUI window and returns the populated view -- */
    /* INTENT[INT-DIR-003 → TC-DIR-006 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * dir_open opens the GUI window again on the same path after a
     * prior close */
    ptView = NULL;
    ptCtx  = (dir_context_t*)dir_open(UC04_TESTDATA, ptLineCtx->bRunning, 
                                                            ST_TRUE, &ptView);
    UC_CHECK("(INT-DIR-003) [Chk] Opening the 'dir' GUI on UC04_1 folder again,"
             " but hiding files", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_DIR_CTX);
    if (gIsObject) 
    {
        UC_TEST("[N] (TC-DIR-006) dir_open second time -> 1 open view", 
                (ptCtx->uiNbViewOpen == 1)); 
    } else printf("  [SKIP] (TC-DIR-006) ST_DIR_CTX Object Check failed\n\n");
    
    if (ptView != NULL) dir_close(&ptView);

    /* -- [DIR]3. dir_open resolves the root path to cwd when szPath is empty -- */
    /* INTENT[INT-DIR-004 → TC-DIR-007 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * dir_open(szPath="") resolves the root to the current working
     * directory instead of failing */
    ptView = NULL;
    _getcwd(szCwd, sizeof(szCwd));
    ptCtx  = (dir_context_t*)dir_open(NULL, ptLineCtx->bRunning, ST_TRUE, &ptView);
    UC_CHECK("(INT-DIR-004) [Chk] Opening the 'dir' GUI with no given path", 
                                                             (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_DIR_CTX);
    if (gIsObject) 
    {
        UC_TEST("[N] (TC-DIR-007) dir_open(szPath=\"\") -> 1 open view, "
                "szRootPath resolved to cwd", 
                (ptCtx->uiNbViewOpen == 1) && ptView != NULL
                 && !strncmp(ptView->szRootPath, szCwd, sizeof(szCwd))); 

    } else printf("  [SKIP] (TC-DIR-007) ST_DIR_CTX Object Check failed\n\n");
    
    if (ptView != NULL) dir_close(&ptView);

    printf("\n--- Test group 1 (robustness) ---\n");

    /* -- [DIR]1. dir_open rejects NULL pptView -- */
    /* -- [DIR]2. dir_open requires an initialized line context (bIsLineRunning) -- */
    /* -- [DIR]6. dir_close rejects NULL pptView -- */
    /* -- [DIR]7. dir_close is idempotent when *pptView is already NULL -- */
    /* INTENT[INT-DIR-005 → TC-DIR-008...012 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * dir_open/dir_close reject invalid parameters before any side
     * effect; dir_close(&NULL) is a safe idempotent no-op */
    UC_INFO("(INT-DIR-005) Robustness tests on dir_open()/dir_close() with NULL params");
    ptView = NULL;
    eResult = dir_open(UC04_TESTDATA, ST_FALSE, ST_FALSE, &ptView);
    UC_TEST("[R] (TC-DIR-008) dir_open(bIsLineRunning=ST_FALSE) -> ST_ERROR",
            eResult == ST_ERROR);
    UC_TEST("[R] (TC-DIR-009) dir_open(bIsLineRunning=ST_FALSE): "
            "*pptView unchanged (NULL)", ptView == NULL);

    eResult = dir_open(UC04_TESTDATA, ptLineCtx->bRunning, ST_FALSE, NULL);
    UC_TEST("[R] (TC-DIR-010) dir_open(NULL pptView) -> ST_ERROR",
            eResult == ST_ERROR);

    eResult = dir_close(NULL);
    UC_TEST("[R] (TC-DIR-011) dir_close(NULL) -> ST_ERROR",
            eResult == ST_ERROR);

    ptNull  = NULL;
    ptCtx  = (dir_context_t*)dir_close(&ptNull);
    UC_CHECK("(INT-DIR-005) [Chk] dir_close(&NULL) is idempotent", 
                                                        (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_DIR_CTX);
    if (gIsObject) 
    {
        UC_TEST("[N] (TC-DIR-012) dir_close(&NULL) -> 0 open view", 
        (ptCtx->uiNbViewOpen == 0)); 
    } else printf("  [SKIP] (TC-DIR-012) ST_DIR_CTX Object Check failed\n\n");

    /* -- [DIR]4. dir_open loads the root's children honoring bShowHidden -- */
    /* -- [DIR]49. Access denied or empty entries leaves the GUI empty -- */
    /* INTENT[INT-DIR-006 → TC-DIR-013...014 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * loading the root's children for a non-existent path yields an
     * empty tree (non-fatal scan failure), not an error - FindFirstFileA
     * returns INVALID_HANDLE_VALUE and the scan loop breaks immediately */
    ptView = NULL;
    ptCtx  = (dir_context_t*)dir_open("nonexistent_path_xyz_st4ever", 
                                      ptLineCtx->bRunning, ST_FALSE, &ptView);
    UC_CHECK("(INT-DIR-006) [Chk] Robustness tests on dir_open()"
                                  " with non-existent path", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_DIR_CTX);
    if (gIsObject) 
    {
        UC_TEST("[N] (TC-DIR-013) dir_open(non-existent path) -> 1 open view",
                (ptCtx->uiNbViewOpen == 1)); 

    } else printf("  [SKIP] (TC-DIR-013) ST_DIR_CTX Object Check failed\n\n");
    
    if (ptView != NULL)
    {
        UC_TEST("[R] (TC-DIR-014) dir_open(non-existent): iFlatCount == 0",
                ptView->iFlatCount == 0);
        dir_close(&ptView);
    }
    else
    {
        TEST_SKIP("[R] (TC-DIR-014) iFlatCount == 0 (open failed)");
    }
}

/* ------------------------------------------------------------------
 * Group 2: bShowHidden filter (P15 / dir -a)
 * ------------------------------------------------------------------ */

/*
 * uc04_test_hidden_filter() - dir_open() bShowHidden ST_FALSE/ST_TRUE
 *
 * Code Coverage:
 *   dir.c:
 *   -- [DIR]2. dir_open requires an initialized line context (bIsLineRunning) --
 *   -- [DIR]9. P15: '.*' entries are skipped unless bShowHidden is set --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc04_test_hidden_filter(void)
{
    line_context_t  *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    dir_view_t      *ptView;
    st_error_t       eResult;
    int              iFlatVisible;
    int              iFlatHidden;
    dir_context_t   *ptDirCtx;

    printf("\n--- Test group 2: bShowHidden filter ---\n");

    /* -- [DIR]9. P15: '.*' entries are skipped unless bShowHidden is set -- */
    /* INTENT[INT-DIR-007 → TC-DIR-015...019 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * dir_open(bShowHidden=ST_FALSE) does not include '.*' entries 
     * dir_open(bShowHidden=ST_TRUE) includes '.*' entries */
    UC_INFO("(INT-DIR-007) Toggling the 'dir' GUI on UC04_1 folder,"
            "with hidden files masked/visible");
    ptView = NULL;
    ptDirCtx = (dir_context_t*)dir_open(UC04_TESTDATA, ptLineCtx->bRunning, ST_FALSE, &ptView);
    UC_TEST("[N] (TC-DIR-015) dir_open(bShowHidden=F) -> ST_NO_ERROR",
            (st_u64_t)ptDirCtx != ST_ERROR);
    iFlatVisible = 0;
    if (ptView != NULL)
    {
        iFlatVisible = ptView->iFlatCount;
        UC_TEST("[N] (TC-DIR-016) bShowHidden=F: iFlatCount == 2 "
                "(visible_dir + visible.txt)", ptView->iFlatCount == 2);
        dir_close(&ptView);
    }
    else
    {
        TEST_SKIP("[N] (TC-DIR-016) bShowHidden=F: iFlatCount (open failed)");
    }

    ptView = NULL;
    ptDirCtx = (dir_context_t*)dir_open(UC04_TESTDATA, ptLineCtx->bRunning, ST_TRUE, &ptView);
    UC_TEST("[N] (TC-DIR-017) dir_open(bShowHidden=T) -> ST_NO_ERROR",
            (st_u64_t)ptDirCtx != ST_ERROR);
    iFlatHidden = 0;
    if (ptView != NULL)
    {
        iFlatHidden = ptView->iFlatCount;
        UC_TEST("[N] (TC-DIR-018) bShowHidden=T: iFlatCount == 4 "
                "(hidden & visible files/folders)",
                ptView->iFlatCount == 4);
        dir_close(&ptView);
    }
    else
    {
        TEST_SKIP("[N] (TC-DIR-018) bShowHidden=T: iFlatCount (open failed)");
    }
    UC_TEST("[N] (TC-DIR-019) bShowHidden=T count > bShowHidden=F count",
            iFlatHidden > iFlatVisible);

    /* -- [DIR]2. dir_open requires an initialized line context (bIsLineRunning) -- */
    /* INTENT[INT-DIR-008 → TC-DIR-020 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * bShowHidden=ST_TRUE with bIsLineRunning=ST_FALSE is still rejected */
    UC_INFO("(INT-DIR-008) Trying the GUI opening with console line not initialized");
    ptView = NULL;
    eResult = dir_open(UC04_TESTDATA, ST_FALSE, ST_TRUE, &ptView);
    UC_TEST("[R] (TC-DIR-020) dir_open(bShowHidden=T, bIsLineRunning=F) "
            "-> ST_ERROR", eResult == ST_ERROR && ptView == NULL);
}

/* ------------------------------------------------------------------
 * Group 3: real console dispatch via line_cmd_dir() (R26 script debug)
 * ------------------------------------------------------------------ */

/*
 * uc04_test_console_dispatch() - drive the real `dir`/`dir -a`/
 * `dir --select`/`dir --unselect` console commands through
 * line_parse_cmd()/line_dispatch()/line_cmd_dir() one line at a time
 * (R26).
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]18. 'dir --select <path>' sets szSelected headlessly --
 *   -- [LINE]19. 'dir' closes any previously open view before opening a new one --
 *   -- [LINE]20. 'dir -a' opens the view with hidden files shown --
 *   -- [LINE]22. 'dir --unselect' clears szSelected headlessly (P70) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc04_test_console_dispatch(void)
{
    static char      szPath[ST_MAX_PATH];
    FILE            *pF;
    line_context_t  *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    char             szBuf[ST_MAX_PATH];

    printf("\n--- Test group 3: real console dispatch (dir/-a/--select/--unselect) ---\n");

    /*************************************************************************/
    // Setup of the test script - 4 calls to 'dir' command with several options
    //
    ptLineCtx->bQuiet = ST_TRUE;      // Remove online info messages (see log file)

    UC_SCRIPT_CREATE(szPath, sizeof(szPath),
                      "use_cases/UC04/dir_dispatch.txt", pF);
    UC_SCRIPT_ADD_LINE(pF, "# UC4 Group 3 dir dispatch\n");
    UC_SCRIPT_ADD_LINE(pF, "dir -a --select " UC04_TESTDATA "/visible.txt\n");
    UC_SCRIPT_ADD_LINE(pF, "dir --unselect\n");
    UC_SCRIPT_ADD_LINE(pF, "dir " UC04_TESTDATA "\n");
    UC_SCRIPT_ADD_LINE(pF, "dir -a " UC04_TESTDATA "\n");
    UC_SCRIPT_CLOSE(pF);

    strncpy(ptLineCtx->szScriptFile, szPath, ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';

    line_enable_script_debug();
    line_run();  // Silently skip the first #Comment line
    //
    // End of the test script setup
    /*************************************************************************/
    
    /* -- [LINE]18. 'dir --select <path>' sets szSelected headlessly -- */
    /* INTENT[INT-DIR-009 → TC-DIR-021...022 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'dir --select <path>' updates szSelected via the real
     * line_cmd_dir() dispatch, without opening a GUI window */
    UC_CHECK("(INT-DIR-009) [Chk] line_run() [dir --select]", line_run());
    memset(szBuf, 0, sizeof(szBuf));
    line_get_selected(szBuf, sizeof(szBuf));
    UC_TEST("[N] (TC-DIR-021) dir --select: szSelected contains "
            "'visible.txt'", strstr(szBuf, "visible.txt") != NULL);
    UC_TEST("[N] (TC-DIR-022) dir --select: no window opened "
            "(ptDirView == NULL)", ptLineCtx->ptDirView == NULL);

    /* -- [LINE]22. 'dir --unselect' clears szSelected headlessly (P70) -- */
    /* INTENT[INT-DIR-010 → TC-DIR-023 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'dir --unselect' clears szSelected via the real line_cmd_dir()
     * dispatch, without opening a GUI window (P70, third means of
     * resetting a selection) */
    UC_CHECK("(INT-DIR-010) [Chk] line_run() [dir --unselect]", line_run());
    memset(szBuf, 0, sizeof(szBuf));
    line_get_selected(szBuf, sizeof(szBuf));
    UC_TEST("[N] (TC-DIR-023) dir --unselect: szSelected is now empty",
            szBuf[0] == '\0');

    /* -- [LINE]19. 'dir' closes any previously open view before opening a new one -- */
    /* INTENT[INT-DIR-011 → TC-DIR-024...025 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'dir <path>' opens a real GUI window for that path, with hidden
     * files not shown by default */
    UC_CHECK("(INT-DIR-011) [Chk] line_run() [dir <path>]", line_run());
    UC_TEST("[N] (TC-DIR-024) dir <path>: ptDirView != NULL",
            ptLineCtx->ptDirView != NULL);
    if (ptLineCtx->ptDirView != NULL)
    {
        UC_TEST("[N] (TC-DIR-025) dir <path>: bShowHidden == ST_FALSE, "
                "iFlatCount == 2",
                ptLineCtx->ptDirView->bShowHidden == ST_FALSE
                && ptLineCtx->ptDirView->iFlatCount == 2);
    }
    else
    {
        TEST_SKIP("[N] (TC-DIR-025) dir <path>: bShowHidden/iFlatCount");
    }

    /* -- [LINE]20. 'dir -a' opens the view with hidden files shown -- */
    /* INTENT[INT-DIR-012 → TC-DIR-026...027 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'dir -a <path>' closes the previous view (LINE15) and reopens
     * with hidden files shown */
    UC_CHECK("(INT-DIR-012) [Chk] line_run() [dir -a <path>]", line_run());
    UC_TEST("[N] (TC-DIR-026) dir -a: ptDirView != NULL",
            ptLineCtx->ptDirView != NULL);
    if (ptLineCtx->ptDirView != NULL)
    {
        UC_TEST("[N] (TC-DIR-027) dir -a: bShowHidden == ST_TRUE, "
                "iFlatCount == 4",
                ptLineCtx->ptDirView->bShowHidden == ST_TRUE
                && ptLineCtx->ptDirView->iFlatCount == 4);
    }
    else
    {
        TEST_SKIP("[N] (TC-DIR-027) dir -a: bShowHidden/iFlatCount");
    }

    /*************************************************************************/
    // Epilogue of test script run
    // R26: one more line_run() call past the last physical line closes
    // the script file and resets bDebugSteps automatically.
    line_run();   // Silently run to complete the debugging steps

    /* Teardown: close the view opened by the script above */
    if (ptLineCtx->ptDirView != NULL)
    {
        dir_close(&ptLineCtx->ptDirView);
    }
    ptLineCtx->bQuiet = ST_FALSE;   // Reset on-line info messages
    //
    // Epilogue of test script run
    /*************************************************************************/
}

/* ------------------------------------------------------------------
 * Group 4: real window keyboard/mouse interaction + D2D spy (R27)
 * ------------------------------------------------------------------ */

#ifdef ST_PLATFORM_WINDOWS

/*
 * uc04_test_window_interaction() - real Win32 keyboard/mouse events
 * driving the real, static dir_handle_key()/dir_handle_click()/
 * dir_handle_scroll(), plus D2D spy verification of dir_render().
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]19. 'dir' closes any previously open view before opening a new one --
 * 
 *   dir.c:
 *   -- [DIR]5. dir_open opens the GUI window and returns the populated view --
 *   -- [DIR]10. ".." row navigates to the parent directory --
 *   -- [DIR]11. directory entry toggles expand/collapse --
 *   -- [DIR]12. file entry commits selection (P11) --
 *   -- [DIR]13. UP moves the cursor selection --
 *   -- [DIR]87. DOWN moves the cursor selection --
 *   -- [DIR]14. ENTER activates the current selection (select/expand/collapse) --
 *   -- [DIR]15. SPACE selects and clears multi-selection (P13/P60) --
 *   -- [DIR]16. CTRL+SPACE toggles multi-selection on files (P14/P60) --
 *   -- [DIR]17. LEFT collapse the selected directory (P12) --
 *   -- [DIR]18. ALT+LEFT navigate the history stack (P10) --
 *   -- [DIR]19. ESCAPE requests a non-blocking window close (P9) --
 *   -- [DIR]20. F5 refreshes the tree preserving expansion (P22) --
 *   -- [DIR]21. 'H'/'h' toggles hidden-file visibility (P21) --
 *   -- [DIR]22. left-click selects a row and expands directories --
 *   -- [DIR]23. mouse wheel adjusts iScrollOffset within bounds --
 *   -- [DIR]24. P11 green background marks the last committed selection --
 *   -- [DIR]25. P14 purple background marks multi-selected files --
 *   -- [DIR]26. dir_render: blue background marks the keyboard cursor selection --
 *   -- [DIR]27. Rows are drawn as ".." / "[+/-] dir/" / file name --
 *   -- [DIR]28. Dir GUI react on GUI_EVT_PAINT, first event creates renderer --
 *   -- [DIR]29. Dir GUI react on GUI_EVT_RESIZE --
 *   -- [DIR]30. Dir GUI react on GUI_EVT_KEY_DOWN and dispatch --
 *   -- [DIR]31. Writes the selected file path to the console selection --
 *   -- [DIR]32. SPACE on a selected entry toggles deselection (P70) --
 *   -- [DIR]33. Dir GUI react on GUI_EVT_MOUSE_DOWN and dispatch --
 *   -- [DIR]34. Dir GUI react on GUI_EVT_SCROLL and dispatch --
 *   -- [DIR]35. Windows two-pass scan lists directories before files --
 *   -- [DIR]36. Log an error when parameter is NULL --
 *   -- [DIR]37. Apply a 4-steps: collect / free / reload / re-expand strategy --
 *   -- [DIR]38. Navigates the tree root to a new path and free the old tree --
 *   -- [DIR]39. Appends a new path to the navigation history --
 *   -- [DIR]40. Adds szPath to the multi-selection set, or removes it if already present --
 *   -- [DIR]41. ALT+RIGHT navigate the history stack (P10) --
 *   -- [DIR]50. Add an ASCII continuous line for files in depths --
 *   -- [DIR]52. Collect the already expanded directories --
 *   -- [DIR]54. Reexpand the previously saved nodes --
 *   -- [DIR]55. recursively walks the expanded tree in depth-first order --
 *   -- [DIR]56. Add an ASCII tree connector prefix per flat entry --
 *   -- [DIR]57. Compute the parent directory --
 *   -- [DIR]59. Sets the window title to 'ST4Ever - Dir: <root path>' (R18) --
 *   -- [DIR]61. iScrollOffset up or down just enough to keep the selected row visible -- 
 *   -- [DIR]62. Computes the parent path and navigates up, unless already at the root --
 *   -- [DIR]63. Reports whether szPath is currently in the multi-selection set --
 *   -- [DIR]69. PAGE_UP scrolls iScrollOffset up by one page --
 *   -- [DIR]70. PAGE_DOWN scrolls iScrollOffset down by one page --
 *   -- [DIR]71. HOME resets the scroll offset and selects the '..' row --
 *   -- [DIR]72. END scrolls to the last page and selects the last flat entry --
 *   -- [DIR]76. Dir GUI react on GUI_EVT_CLOSE and release the renderer --
 *   -- [DIR]78. RIGHT expand the selected directory (P12) --
 *   -- [DIR]80. Compute number of visible rows from view cells height --
 *   -- [DIR]82. Compute the maximum scrollable rows from visible rows --
 *   -- [DIR]84. Clamp min/max scroll offsets in ptView structure --
 *   -- [DIR]86. Send all the visible rows to the GUI renderer --
 *   -- [DIR]87. DOWN moves the cursor selection --
 *
 *   Tags [DIR]46,47,48,51,53,58,60,64,65,66,67,68,73,74,75,77,79,81,83,85
 *   are analyzed but never referenced below - see the "Untestable tag
 *   rationale" block near the end of this file (R24.2) for why each one
 *   cannot be reached from any use_case_*.c test.
 *
 *   win_gui.c:
 *   -- [EVT]1. Inject a real WM_KEYDOWN and wait uiEventDelayMs --
 *   -- [EVT]2. Inject a real WM_CHAR and wait uiEventDelayMs --
 *   -- [EVT]3. Inject a real WM_LBUTTONDOWN and wait uiEventDelayMs --
 *   -- [EVT]4. Inject a real WM_MOUSEWHEEL and wait uiEventDelayMs --
 *   -- [EVT]5. Inject a real CTRL+<key> chord via bracketing keybd_event() --
 *   -- [EVT]6. Inject a real ALT+<key> chord via bracketing keybd_event() --
 *   -- [EVT]7. Inject a real WM_SIZE and wait uiEventDelayMs --
 *
 *   win_D2D.c:
 *   -- [SPY]13. Scan the ring buffer for the last DrawText spy containing szNeedle --
 *   -- [SPY]14. Scan the ring buffer for the last FillRectangle spy matching the exact color --
 *   -- [SPY]15. Count the number of spies matching FillRectangle exact color --
 * 
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc04_test_window_interaction(void)
{
    // Line & GUI context variables
    line_context_t      *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    gui_context_t       *ptGUICtx  = (gui_context_t *)ptCtx->ptGUICtx;
    dir_view_t          *ptView;
    struct gui_window_s *ptWnd;

    // Debug script variables
    static char      szPath[ST_MAX_PATH];
    FILE            *pF;

    // Renderer & Spies & Events variables
    HWND             hNative;
    int              iClickY;
    renderer_t       ptRenderer;
    win_d2d_ctx_t   *ptD2D;
    int              iFound;    // Index of found D2D Spy (text, fill, ...)
    int              iNewFound; // Index of another D2D Spy of the same category
    st_bool_t        bWndStillOpen; // gui_is_window_open() result (ESC teardown)

    ptGUICtx->bActiveSpies = ST_TRUE;

    printf("\n--- Test group 4: real window keyboard/mouse + D2D spy ---\n");

    /*************************************************************************/
    // Setup of the test script - one single 'dir <path>' call
    //
    ptLineCtx->bQuiet = ST_TRUE;      // Remove online info messages (see log file)

    UC_SCRIPT_CREATE(szPath, sizeof(szPath),
                      "use_cases/UC04/dir_group4.txt", pF);
    UC_SCRIPT_ADD_LINE(pF, "# UC4 Group 4 'dir' command for GUI handling \n");
    UC_SCRIPT_ADD_LINE(pF, "dir " UC04_TESTDATA "\n");
    UC_SCRIPT_ADD_LINE(pF, "dir " UC04_TESTDATA_SCROLL "\n");
    UC_SCRIPT_ADD_LINE(pF, "dir " UC04_TESTDATA "\n");
    UC_SCRIPT_ADD_LINE(pF, "where\n");
    UC_SCRIPT_CLOSE(pF);

    strncpy(ptLineCtx->szScriptFile, szPath, ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';

    line_enable_script_debug();
    line_run();  // Silently skip the first #Comment line
    //
    // End of the test script setup
    /*************************************************************************/

    /* -- [LINE]19. 'dir' closes any previously open view before opening a new one -- */
    /* -- [DIR]5. dir_open opens the GUI window and returns the populated view -- */
    /* -- [DIR]28. Dir GUI react on GUI_EVT_PAINT, first event creates renderer -- */
    /* INTENT[INT-DIR-013 → TC-DIR-028 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'dir <path>' opens a real GUI window for that path */
    line_run();
    ptView = ptLineCtx->ptDirView;
    UC_TEST("(INT-DIR-013) [Chk] line_run() [dir <path>] - "
            "check for valid GUI pointer", ptView != NULL);
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-DIR-028...101) window interaction group "
                  "(dir_open failed)");
        return;
    }
    platform_sleep_ms(WIN_REPAINT_DELAY_MS); /* let the first PAINT create the renderer */

    ptWnd      = (struct gui_window_s *)ptView->hWnd;
    hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
    ptRenderer = (renderer_t)ptWnd->ptRenderer;
    ptD2D      = (ptRenderer != NULL)
               ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;

    UC_TEST("[N] (TC-DIR-028) native HWND obtained and renderer is created", 
                hNative != NULL && ptD2D != NULL);
    if (hNative == NULL || ptD2D == NULL)
    {
        TEST_SKIP("[N] (TC-DIR-029...101) window interaction group "
                  "(no native HWND or no available renderer)");
        dir_close(&ptView);
        return;
    }

    /* -- [EVT]1. Inject a real WM_KEYDOWN and wait uiEventDelayMs -- */
    /* -- [DIR]30. Dir GUI react on GUI_EVT_KEY_DOWN and dispatch -- */
    /* -- [DIR]13. UP moves the cursor selection -- */
    /* -- [DIR]87. DOWN moves the cursor selection -- */
    /* -- [DIR]35. Windows two-pass scan lists directories before files -- */
    /* -- [SPY]13. Scan the ring buffer for the last DrawText spy containing szNeedle -- */
    /* INTENT[INT-DIR-014 → TC-DIR-029...032 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * real WM_KEYDOWN(VK_DOWN)/WM_KEYDOWN(VK_UP) events move
     * ptView->iSelectedFlat through the real dir_handle_key() code
     * path (default selection is -1, the ".." row); flat index 0
     * landing on 'visible_dir' (a directory) before 'visible.txt'
     * (a file) also exercises the two-pass dirs-before-files scan
     * order (P15/dir_node_load_children) */
    UC_INFO("(INT-DIR-014) Injecting KEYDOWN events for UP/DOWN moves");
    win_D2D_spy_reset(ptD2D);
    
    UC_TEST("[N] (TC-DIR-029) initial selection is '..' (iSelectedFlat==-1)",
            ptView->iSelectedFlat == -1);
    win_evt_send_key(ptWnd, VK_DOWN);
    iFound  = win_D2D_spy_find_text("visible_dir", ptD2D);
    UC_TEST("[N] (TC-DIR-030) DOWN selects flat index 0 (visible_dir)",
            ptView->iSelectedFlat == 0 && iFound >= 0);
    win_evt_send_key(ptWnd, VK_DOWN);
    iNewFound  = win_D2D_spy_find_text("visible.txt", ptD2D);
    UC_TEST("[N] (TC-DIR-031) DOWN again selects flat index 1 (visible.txt)",
            ptView->iSelectedFlat == 1 && iNewFound >= 0);
    win_evt_send_key(ptWnd, VK_UP);
    iNewFound  = win_D2D_spy_find_text("visible_dir", ptD2D);
    UC_TEST("[N] (TC-DIR-032) UP moves back to flat index 0",
            ptView->iSelectedFlat == 0 && iNewFound >= 0 && iFound != iNewFound);

    /* -- [DIR]30. Dir GUI react on GUI_EVT_KEY_DOWN and dispatch -- */
    /* -- [DIR]17. LEFT collapse the selected directory (P12) -- */
    /* -- [DIR]11. directory entry toggles expand/collapse -- */
    /* -- [DIR]14. ENTER activates the current selection (select/expand/collapse) -- */
    /* -- [DIR]36. Log an error when parameter is NULL -- */
    /* -- [DIR]55. recursively walks the expanded tree in depth-first order -- */
    /* -- [DIR]78. RIGHT expand the selected directory (P12) -- */
    /* INTENT[INT-DIR-015 → TC-DIR-033...036/104...105 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * on the selected directory row (visible_dir, flat index 0): RIGHT
     * expands, LEFT collapses, ENTER toggles again via dir_activate_sel;
     * each transition rebuilds the flat render list (iFlatCount 2<->4) */
    UC_INFO("(INT-DIR-015) Injecting KEYDOWN events on folders"
            " for LEFT/RIGHT/ENTER for expand/collapse");
    win_D2D_spy_reset(ptD2D);
    
    win_evt_send_key(ptWnd, VK_RIGHT);
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file002", ptD2D);
    UC_TEST("[N] (TC-DIR-033) RIGHT expands visible_dir : 4 visible files"
            " and [-] indicator is shown",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE &&
            ptView->iFlatCount == 4 && iFound >= 0 && iNewFound >= 0);

	win_evt_send_key(ptWnd, VK_RIGHT);
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file002", ptD2D);
    UC_TEST("[N] (TC-DIR-104) A second RIGHT on expanded folder does not change anything",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE &&
            ptView->iFlatCount == 4 && iFound >= 0 && iNewFound >= 0);

    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_LEFT);
    iFound    = win_D2D_spy_find_text("[+] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file002", ptD2D);
    UC_TEST("[N] (TC-DIR-034) LEFT collapses visible_dir : 2 visible files"
            " and [+] indicator is shown",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE &&
            ptView->iFlatCount == 2 && iFound >= 0 && iNewFound == -1);

    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_LEFT);
    iFound    = win_D2D_spy_find_text("[+] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file002", ptD2D);
    UC_TEST("[N] (TC-DIR-105) A second LEFT on collapsed folder does not change anything",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE &&
            ptView->iFlatCount == 2 && iFound >= 0 && iNewFound == -1);
			
printf("--> iFlatcount = %d, iFound = %d, iNewFound = %d\n", ptView->iFlatCount,
										iFound, iNewFound);

    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_RETURN);
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file001", ptD2D);
    UC_TEST("[N] (TC-DIR-035) ENTER toggles visible_dir back to expanded",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE &&
            ptView->iFlatCount == 4 && iFound >= 0 && iNewFound >= 0);
    
    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_RETURN);
    iFound    = win_D2D_spy_find_text("[+] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file001", ptD2D);
    UC_TEST("[N] (TC-DIR-036) ENTER toggles visible_dir back to collapsed",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE &&
            ptView->iFlatCount == 2 && iFound >= 0 && iNewFound == -1);

    /* -- [DIR]50. Add an ASCII continuous line for files in depths -- */
    /* -- [DIR]56. Add an ASCII tree connector prefix per flat entry -- */
    /* INTENT[INT-DIR-028 → TC-DIR-093,094 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * Expansion shows continuous line for files in depths  followed by 
     * "+-- " for the non-last child, "\-- " for the last one */
    UC_INFO("(INT-DIR-028) Checking dir_build_prefix ASCII connectors on visible_dir's children");
    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_RIGHT); /* re-expand visible_dir */
    UC_TEST("[N] (TC-DIR-093) file001 (not-last child) drawn with "
            "'|   +-- ' prefix",
            win_D2D_spy_find_text("|   +-- file001", ptD2D) >= 0);
    UC_TEST("[N] (TC-DIR-094) file002 (last child) drawn with "
            "'|   \\-- ' prefix",
            win_D2D_spy_find_text("|   \\-- file002", ptD2D) >= 0);
    win_evt_send_key(ptWnd, VK_LEFT); /* re-collapse: restores the
                                        * baseline INT-DIR-016 expects */

    /* -- [DIR]12. file entry commits selection (P11) -- */
    /* -- [DIR]14. ENTER activates the current selection (select/expand/collapse) -- */
    /* -- [DIR]30. Dir GUI react on GUI_EVT_KEY_DOWN and dispatch -- */
    /* -- [DIR]31. Writes the selected file path to the console selection -- */
    /* -- [DIR]32. SPACE on a selected entry toggles deselection (P70) -- */
    /* INTENT[INT-DIR-016 → TC-DIR-037...041 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * ENTER on a file row commits the selection to both
     * ptView->szLastSelected (P11) and the console's szSelected */
    UC_INFO("(INT-DIR-016) Injecting ENTER keydown events on a file for selection");
    win_D2D_spy_reset(ptD2D);

    win_evt_send_key(ptWnd, VK_DOWN); /* -> flat index 1 (visible.txt) */
    iFound  = win_D2D_spy_find_text("visible.txt", ptD2D);
    UC_TEST("[N] (TC-DIR-037) DOWN highlights flat index 1 (visible.txt) without selecting it",
            ptView->iSelectedFlat == 1 && iFound >= 0 && ptLineCtx->szSelected[0] == '\0');

    win_evt_send_key(ptWnd, VK_RETURN);
    UC_TEST("[N] (TC-DIR-038) ENTER on file: szLastSelected has "
            "'visible.txt'", strstr(ptView->szLastSelected, "visible.txt")
            != NULL);
    UC_TEST("[N] (TC-DIR-039) ENTER on file: console szSelected has "
                "'visible.txt'", strstr(ptLineCtx->szSelected, "visible.txt") != NULL);
    
                win_evt_send_key(ptWnd, VK_RETURN);
    UC_TEST("[N] (TC-DIR-040) ENTER again on file: console szSelected still has "
                "'visible.txt'", strstr(ptLineCtx->szSelected, "visible.txt") != NULL);
    
                win_evt_send_key(ptWnd, VK_SPACE);
    UC_TEST("[N] (TC-DIR-041) SPACE toggles console szSelected", 
                 ptLineCtx->szSelected[0] == '\0');
    
    /* -- [DIR]14. ENTER activates the current selection (select/expand/collapse) -- */
    /* -- [DIR]15. SPACE selects and clears multi-selection (P13/P60) -- */
    /* -- [DIR]31. Writes the selected file path to the console selection -- */
    /* -- [DIR]32. SPACE on a selected entry toggles deselection (P70) -- */
    /* INTENT[INT-DIR-017 → TC-DIR-042...048 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * dir_handle_key() SPACE (no CTRL) selects the directory row and
     * clears any multi-selection, without toggling expand/collapse */
    UC_INFO("(INT-DIR-017) Injecting SPACE on directory for selection");
    
    win_evt_send_key(ptWnd, VK_UP); /* -> flat index 0 (visible_dir) */
    win_evt_send_key(ptWnd, VK_SPACE);
    UC_TEST("[N] (TC-DIR-042) SPACE on visible_dir: szLastSelected has "
            "'visible_dir'", strstr(ptView->szLastSelected, "visible_dir")
            != NULL);
    UC_TEST("[N] (TC-DIR-043) SPACE did not expand/collapse the directory",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE && ptView->iFlatCount == 2);

    win_evt_send_key(ptWnd, VK_RETURN);
    UC_TEST("[N] (TC-DIR-044) RETURN expand the directory",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE && ptView->iFlatCount == 4);
    UC_TEST("[N] (TC-DIR-045) Selection is still on visible_dir",
            strstr(ptLineCtx->szSelected, "visible_dir"));

    win_evt_send_key(ptWnd, VK_SPACE);
    UC_TEST("[N] (TC-DIR-046) SPACE toggles directory selection to none",
            ptLineCtx->szSelected[0] == '\0');

    win_evt_send_key(ptWnd, VK_RETURN);
    UC_TEST("[N] (TC-DIR-047) RETURN collapses the directory",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE && ptView->iFlatCount == 2);
    UC_TEST("[N] (TC-DIR-048) Selection is still empty",
            ptLineCtx->szSelected[0] == '\0');

    /* -- [DIR]16. CTRL+SPACE toggles multi-selection on files (P14/P60) -- */
    /* -- [DIR]40. Adds szPath to the multi-selection set, or removes it if already present -- */
    /* -- [EVT]5. Inject a real CTRL+<key> chord via bracketing keybd_event() -- */
    /* INTENT[INT-DIR-018 → TC-DIR-049...051 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * CTRL+SPACE on a file toggles multi-selection (P14) and clears
     * the single (green) selection first (P60 exclusivity) */
    UC_INFO("(INT-DIR-018) Injecting CTRL+SPACE for multi-selection");
    
    win_evt_send_key(ptWnd, VK_DOWN); /* -> flat index 1 (visible.txt) */
    win_evt_send_ctrl_key(ptWnd, VK_SPACE);
    UC_TEST("[N] (TC-DIR-049) CTRL+SPACE on visible.txt: "
            "iMultiSelCount == 1", ptView->iMultiSelCount == 1);
    UC_TEST("[N] (TC-DIR-050) CTRL+SPACE: aszMultiSel[0] has "
            "'visible.txt'",
            ptView->iMultiSelCount > 0
            && strstr(ptView->aszMultiSel[0], "visible.txt") != NULL);
    UC_TEST("[N] (TC-DIR-051) CTRL+SPACE clears the single "
            "selection (P60)", ptView->szLastSelected[0] == '\0');

    /* -- [DIR]15. SPACE selects and clears multi-selection (P13/P60) -- */
    /* -- [DIR]32. SPACE on a selected entry toggles deselection (P70) -- */
    /* INTENT[INT-DIR-019 → TC-DIR-052...054 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a later plain SPACE clears the multi-selection set (P60
     * exclusivity, the other direction) pressing SPACE again on the same 
     * (already-selected) row clears the single selection instead of re-committing it */
    UC_INFO("(INT-DIR-019) Clearing CTRL+SPACE multi-selection with a plain SPACE");
    
    win_evt_send_key(ptWnd, VK_UP); /* -> flat index 0 (visible_dir) */
    win_evt_send_key(ptWnd, VK_SPACE);
    UC_TEST("[N] (TC-DIR-052) plain SPACE clears multi-selection "
            "(iMultiSelCount == 0)", ptView->iMultiSelCount == 0);
    UC_TEST("[N] (TC-DIR-053) plain SPACE re-commits visible_dir "
            "(szLastSelected has 'visible_dir')",
            strstr(ptView->szLastSelected, "visible_dir") != NULL);

    win_evt_send_key(ptWnd, VK_SPACE); /* same row (visible_dir), still selected */
    UC_TEST("[N] (TC-DIR-054) SPACE toggle on already-selected "
            "visible_dir: szLastSelected is now empty",
            ptView->szLastSelected[0] == '\0');

    /* -- [DIR]22. left-click selects a row and expands directories -- */
    /* -- [DIR]33. Dir GUI react on GUI_EVT_MOUSE_DOWN and dispatch -- */
    /* -- [EVT]3. Inject a real WM_LBUTTONDOWN and wait uiEventDelayMs -- */
    /* INTENT[INT-DIR-020 → TC-DIR-055...058 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a left-click on the visible_dir row (row 1, below the ".." row 0)
     * selects it and toggles expand via dir_activate_sel */
    UC_INFO("(INT-DIR-020) Injecting a mouse L-Click on directory for expand/collapse");
    iClickY = ptView->iCellH + (ptView->iCellH / 2);
    
    win_D2D_spy_reset(ptD2D);
    win_evt_send_click(ptWnd, 20, iClickY);
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file001", ptD2D);
    UC_TEST("[N] (TC-DIR-055) click on visible_dir row: iSelectedFlat == 0",
            ptView->iSelectedFlat == 0);
    UC_TEST("[N] (TC-DIR-056) click expands the directory",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE && ptView->iFlatCount == 4
            && iFound >= 0 && iNewFound >= 0);
    
    win_D2D_spy_reset(ptD2D);
    win_evt_send_click(ptWnd, 20, iClickY);
    iFound    = win_D2D_spy_find_text("[+] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("file001", ptD2D);
    UC_TEST("[N] (TC-DIR-057) click again on visible_dir row: iSelectedFlat == 0",
            ptView->iSelectedFlat == 0);
    UC_TEST("[N] (TC-DIR-058) L-Click collapses the open directory",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE && ptView->iFlatCount == 2
            && iFound >= 0 && iNewFound == -1);
    
    /* -- [DIR]23. mouse wheel adjusts iScrollOffset within bounds -- */
    /* -- [DIR]29. Dir GUI react on GUI_EVT_RESIZE -- */
    /* -- [DIR]34. Dir GUI react on GUI_EVT_SCROLL and dispatch -- */
    /* -- [EVT]4. Inject a real WM_MOUSEWHEEL and wait uiEventDelayMs -- */
    /* -- [EVT]7. Inject a real WM_SIZE and wait uiEventDelayMs -- */
    /* -- [LINE]19. 'dir' closes any previously open view before opening a new one -- */
    /* INTENT[INT-DIR-021 → TC-DIR-059...065 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * Use 'testdata_scroll' folder (14 flat files) and RESIZE event to test
     * scrolling adjustment and mouse wheel events */
        const int iVisRowsSmall = 6;  /* Set resize to 6 rows incl. ".."  */
        int       iResizeH;

        line_run();  /* script line 3: "dir <testdata_scroll>" */
        ptView = ptLineCtx->ptDirView;
        UC_TEST("(INT-DIR-021) [Chk] line_run() [dir testdata_scroll]",
                ptView != NULL);
        if (ptView == NULL)
        {
            TEST_SKIP("[N] (TC-DIR-059...064) resize+scroll pagination "
                      "(dir_open on testdata_scroll failed)");
        }
        else
        {
            platform_sleep_ms(WIN_REPAINT_DELAY_MS); /* let the first PAINT create the renderer */

            ptWnd      = (struct gui_window_s *)ptView->hWnd;
            hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
            ptRenderer = (renderer_t)ptWnd->ptRenderer;
            ptD2D      = (ptRenderer != NULL)
                       ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;

            UC_TEST("[N] (TC-DIR-059) default-size view shows the whole "
                    "scroll fixture without scrolling",
                    ptView->iFlatCount == UC04_SCROLL_FILE_COUNT
                    && ptView->iScrollOffset == 0
                    && win_D2D_spy_find_text("file01.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file14.txt", ptD2D) >= 0);

            /* Shrink the window so only iVisRowsSmall rows fir at once */
            iResizeH = iVisRowsSmall * ptView->iCellH;
            win_D2D_spy_reset(ptD2D);
            win_evt_send_resize(ptWnd, 300, iResizeH);
            UC_TEST("[N] (TC-DIR-060) resize down updates iWndWidth/"
                    "iWndHeight", ptView->iWndWidth == 300
                    && ptView->iWndHeight == iResizeH);

            platform_sleep_ms(WIN_REPAINT_DELAY_MS);
            UC_TEST("[N] (TC-DIR-061) after resize, only the first page "
                    "is rendered (file01..file05 shown)",
                    win_D2D_spy_find_text("file01.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file05.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file06.txt", ptD2D) == -1
                    && win_D2D_spy_find_text("file14.txt", ptD2D) == -1);

            win_D2D_spy_reset(ptD2D);
            win_evt_send_wheel(ptWnd, -3);
            platform_sleep_ms(WIN_REPAINT_DELAY_MS);
            UC_TEST("[N] (TC-DIR-062) wheel scroll of -3 moves the "
                    "window down 3 rows (file03..file08 shown)",
                    ptView->iScrollOffset == 3
                    && win_D2D_spy_find_text("file01.txt", ptD2D) == -1
                    && win_D2D_spy_find_text("file02.txt", ptD2D) == -1
                    && win_D2D_spy_find_text("file03.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file08.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file09.txt", ptD2D) == -1);

            win_D2D_spy_reset(ptD2D);
            win_evt_send_wheel(ptWnd, -20); /* far past iMaxScroll */
            platform_sleep_ms(WIN_REPAINT_DELAY_MS);
            UC_TEST("[N] (TC-DIR-063) wheel scroll clamps at iMaxScroll "
                    "(last page: file09..file14 all shown)",
                    ptView->iScrollOffset
                        == (UC04_SCROLL_FILE_COUNT + 1 - iVisRowsSmall)
                    && win_D2D_spy_find_text("file09.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file14.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("..", ptD2D) == -1);

            win_D2D_spy_reset(ptD2D);
            win_evt_send_wheel(ptWnd, 20); /* far past 0 */
            platform_sleep_ms(WIN_REPAINT_DELAY_MS);
            UC_TEST("[N] (TC-DIR-064) wheel scroll clamps back at 0 "
                    "('..' and file01..file05 shown again)",
                    ptView->iScrollOffset == 0
                    && win_D2D_spy_find_text("..", ptD2D) >= 0
                    && win_D2D_spy_find_text("file01.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file05.txt", ptD2D) >= 0);

            /* -- [DIR]61. iScrollOffset up or down just enough to keep the selected row visible -- */
            /* -- [DIR]69. PAGE_UP scrolls iScrollOffset up by one page -- */
            /* -- [DIR]70. PAGE_DOWN scrolls iScrollOffset down by one page -- */
            /* -- [DIR]80. Compute number of visible rows from view cells height -- */
            /* -- [DIR]82. Compute the maximum scrollable rows from visible rows -- */
            /* -- [DIR]84. Clamp min/max scroll offsets in ptView structure -- */
            /* INTENT[INT-DIR-030 → TC-DIR-096...100 → REQ-xxx-yyy → UFR-xxx-yyy]:
             * with the window still shrunk to iVisRowsSmall (6) rows:
             * moving the keyboard cursor DOWN past the visible window
             * makes dir_scroll_to_sel() auto-scroll to keep it visible
             * (distinct from the wheel-driven dir_handle_scroll above);
             * PAGE_DOWN/PAGE_UP then scroll by a full page, clamped at
             * iMaxScroll/0 */
            UC_INFO("(INT-DIR-030) DOWN past the visible window auto-scrolls; PAGE_DOWN/PAGE_UP move by a page");

            /* iSelectedFlat==-1, iScrollOffset==0 here (TC-DIR-064).
             * 6 DOWNs: -1->0->1->2->3->4->5 - flat idx 5 is row 6,
             * one past the 6 visible rows [0..5], forcing a scroll. */
            win_evt_send_key(ptWnd, VK_DOWN);
            win_evt_send_key(ptWnd, VK_DOWN);
            win_evt_send_key(ptWnd, VK_DOWN);
            win_evt_send_key(ptWnd, VK_DOWN);
            win_evt_send_key(ptWnd, VK_DOWN);
            win_D2D_spy_reset(ptD2D);
            win_evt_send_key(ptWnd, VK_DOWN);
            UC_TEST("[N] (TC-DIR-096) DOWN onto flat idx 5 auto-scrolls "
                    "(iScrollOffset==1, '..' scrolled off, file06 visible)",
                    ptView->iSelectedFlat == 5 && ptView->iScrollOffset == 1
                    && win_D2D_spy_find_text("..", ptD2D) == -1
                    && win_D2D_spy_find_text("file06.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file07.txt", ptD2D) == -1);

            win_D2D_spy_reset(ptD2D);
            win_evt_send_key(ptWnd, VK_PRIOR); /* PAGE_UP */
            UC_TEST("[N] (TC-DIR-097) PAGE_UP scrolls up by one page "
                    "(iScrollOffset==0, unclamped: 1-6 would be negative)",
                    ptView->iScrollOffset == 0
                    && win_D2D_spy_find_text("..", ptD2D) >= 0
                    && win_D2D_spy_find_text("file05.txt", ptD2D) >= 0);

            win_D2D_spy_reset(ptD2D);
            win_evt_send_key(ptWnd, VK_NEXT); /* PAGE_DOWN */
            UC_TEST("[N] (TC-DIR-098) PAGE_DOWN scrolls down by one page "
                    "(iScrollOffset==6, file06..file11 shown)",
                    ptView->iScrollOffset == 6
                    && win_D2D_spy_find_text("file06.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file11.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file01.txt", ptD2D) == -1
                    && win_D2D_spy_find_text("file12.txt", ptD2D) == -1);

            win_D2D_spy_reset(ptD2D);
            win_evt_send_key(ptWnd, VK_NEXT); /* PAGE_DOWN again: clamps */
            UC_TEST("[N] (TC-DIR-099) PAGE_DOWN clamps at iMaxScroll "
                    "(iScrollOffset==9, last page file09..file14)",
                    ptView->iScrollOffset == 9
                    && win_D2D_spy_find_text("file09.txt", ptD2D) >= 0
                    && win_D2D_spy_find_text("file14.txt", ptD2D) >= 0);

            win_D2D_spy_reset(ptD2D);
            win_evt_send_key(ptWnd, VK_PRIOR); /* PAGE_UP */
            win_evt_send_key(ptWnd, VK_PRIOR); /* PAGE_UP again: clamps at 0 */
            UC_TEST("[N] (TC-DIR-100) two PAGE_UPs clamp back at 0 "
                    "('..' and file01..file05 shown again)",
                    ptView->iScrollOffset == 0
                    && win_D2D_spy_find_text("..", ptD2D) >= 0
                    && win_D2D_spy_find_text("file01.txt", ptD2D) >= 0);

        /* Restore the shared 'testdata' fixture for the remaining
         * Group 4 tests */
        line_run();  /* script line 4: "dir <testdata>" */
        ptView = ptLineCtx->ptDirView;
        UC_TEST("[N] (TC-DIR-065) 'testdata' fixture restored after "
                "the scroll pagination excursion",
                ptView != NULL && ptView->iFlatCount == 2);
        if (ptView == NULL)
        {
            TEST_SKIP("[N] (TC-DIR-066...101) window interaction group "
                      "(dir_open on testdata restore failed)");
            return;
        }
        platform_sleep_ms(WIN_REPAINT_DELAY_MS); /* let the first PAINT create the renderer */

        ptWnd      = (struct gui_window_s *)ptView->hWnd;
        hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
        ptRenderer = (renderer_t)ptWnd->ptRenderer;
        ptD2D      = (ptRenderer != NULL)
                   ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;

        /* A freshly dir_open()'d view always starts with the cursor on
         * ".." (iSelectedFlat == -1, dir.c [DIR]5). The rest of Group 4
         * expects the cursor already sitting on visible_dir */
        win_evt_send_key(ptWnd, VK_DOWN);
    }

    /* -- [DIR]21. 'H'/'h' toggles hidden-file visibility (P21) -- */
    /* -- [DIR]37. Apply a 4-steps: collect / free / reload / re-expand strategy -- */
    /* -- [DIR]52. Collect the already expanded directories -- */
    /* -- [DIR]54. Reexpand the previously saved nodes -- */
    /* -- [EVT]2. Inject a real WM_CHAR and wait uiEventDelayMs -- */
    /* INTENT[INT-DIR-022 → TC-DIR-066...071 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * 'H'/'h' toggle bShowHidden while preserving both the current
     * expansion state and the cursor position, exactly like F5 (P22) -
     * the 3-phase collect/reload/re-expand of dir_refresh_tree is what
     * makes that persistence possible */
    UC_INFO("(INT-DIR-022) Expanding visible_dir before toggling hidden files");

    win_evt_send_key(ptWnd, VK_RETURN); /* expand visible_dir (flat idx 0) */
    UC_TEST("[N] (TC-DIR-066) RETURN expands visible_dir before the "
            "H/h persistence test",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE
            && ptView->iFlatCount == 4 && ptView->iSelectedFlat == 0);

    win_D2D_spy_reset(ptD2D);
    win_evt_send_char(ptWnd, 'H');
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text(".secret", ptD2D);
    UC_TEST("[N] (TC-DIR-067) 'H' toggles bShowHidden ON while "
            "visible_dir stays expanded (iFlatCount == 7)",
            ptView->bShowHidden == ST_TRUE && ptView->iFlatCount == 7
            && iFound >= 0 && iNewFound >= 0);
    UC_TEST("[N] (TC-DIR-068) 'H' preserves the cursor position "
            "instead of resetting it to -2",
            ptView->iSelectedFlat == 0);

    win_D2D_spy_reset(ptD2D);
    win_evt_send_char(ptWnd, 'h');
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text(".secret", ptD2D);
    UC_TEST("[N] (TC-DIR-069) 'h' toggles bShowHidden back OFF while "
            "visible_dir stays expanded",
            ptView->bShowHidden == ST_FALSE && ptView->iFlatCount == 4
            && iFound >= 0 && iNewFound == -1);
    UC_TEST("[N] (TC-DIR-070) 'h' preserves the cursor position too",
            ptView->iSelectedFlat == 0);

    win_evt_send_key(ptWnd, VK_RETURN); /* back to the baseline used below */
    UC_TEST("[N] (TC-DIR-071) RETURN re-collapses visible_dir "
            "(baseline for the next groups)",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE
            && ptView->iFlatCount == 2);

    /* -- [DIR]20. F5 refreshes the tree preserving expansion (P22) -- */
    /* -- [DIR]37. Apply a 4-steps: collect / free / reload / re-expand strategy -- */
    /* INTENT[INT-DIR-023 → TC-DIR-072...076 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * F5 reloads the tree from disk and keep the current visible expansion.
     * The entry count is unchanged since nothing changed on disk */
    UC_INFO("(INT-DIR-023) Injecting F5 to reload view after adding a file in 'visible_dir'");

    win_evt_send_key(ptWnd, VK_F5);

    /* iSelectedFlat is already 0 (visible_dir) coming out of the H/h
     * block above and F5 preserves it (P22) */
    win_evt_send_key(ptWnd, VK_RETURN);
    UC_TEST("[N] (TC-DIR-072) RETURN expand the directory 'visible_dir'",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE && ptView->iFlatCount == 4);

    FILE *pfTemp = fopen(UC04_DUMMY_FILE, "w");
    fclose(pfTemp);

    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_F5);
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("dummy.file", ptD2D);
    UC_TEST("[N] (TC-DIR-073) F5 shows a new entry in 'visible_dir'",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE && ptView->iFlatCount == 5
            && iFound >= 0 && iNewFound >= 0);

    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_RETURN);
    iFound    = win_D2D_spy_find_text("[+] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("dummy.file", ptD2D);
    UC_TEST("[N] (TC-DIR-074) F5 shows a new entry in 'visible_dir'",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE && ptView->iFlatCount == 2
            && iFound >= 0 && iNewFound == -1);

    remove(UC04_DUMMY_FILE);
    win_evt_send_key(ptWnd, VK_F5);

    UC_TEST("[N] (TC-DIR-075) F5 does not change the current collapsed view",
            ptView->aptFlat[0].ptNode->bExpanded == ST_FALSE && ptView->iFlatCount == 2);
    
    win_D2D_spy_reset(ptD2D);
    win_evt_send_key(ptWnd, VK_RETURN);
    iFound    = win_D2D_spy_find_text("[-] visible_dir", ptD2D);
    iNewFound = win_D2D_spy_find_text("dummy.file", ptD2D);
    UC_TEST("[N] (TC-DIR-076) A new expand after F5 should reflect the removal",
            ptView->aptFlat[0].ptNode->bExpanded == ST_TRUE && ptView->iFlatCount == 4
            && iFound >= 0 && iNewFound == -1);

    /* -- [DIR]10. ".." row navigates to the parent directory -- */
    /* -- [DIR]18. ALT+LEFT navigate the history stack (P10) -- */
    /* -- [DIR]41. ALT+RIGHT navigate the history stack (P10) -- */
    /* -- [DIR]38. Navigates the tree root to a new path and free the old tree -- */
    /* -- [DIR]39. Appends a new path to the navigation history -- */
    /* -- [DIR]57. Compute the parent directory -- */
    /* -- [DIR]62. Computes the parent path and navigates up, unless already at the root -- */
    /* -- [EVT]6. Inject a real ALT+<key> chord via bracketing keybd_event() -- */
    /* INTENT[INT-DIR-024 → TC-DIR-077...080 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * ENTER on the ".." row navigates up (dir_navigate_up, which calls
     * dir_get_parent_path), pushing a new history entry
     * (dir_nav_history_push); ALT+LEFT then goes back to the original
     * root, ALT+RIGHT goes forward to the parent again, each swap
     * performed by dir_navigate_to */
    /* -- [DIR]71. HOME resets the scroll offset and selects the '..' row -- */
    UC_INFO("(INT-DIR-024) Using HOME to set selection on '..' and navigate in other folder");
    win_evt_send_key(ptWnd, VK_HOME); /* -> select '..' row */
    UC_TEST("[N] (TC-DIR-077) HOME selects '..' and resets the scroll "
            "offset (iSelectedFlat==-1, iScrollOffset==0)",
            ptView->iSelectedFlat == -1 && ptView->iScrollOffset == 0);
    {
        /* ADAPTED: session 2026-07-18 (Tonton Marcel review) - INT-
         * DIR-021 now switches fixtures via two extra real 'dir'
         * script commands (script lines 3-4), which - like every
         * 'dir' call in this binary, including Group 3's console
         * dispatch tests - grows the static navigation history
         * g_line_aDirNavHist (line.c BUG-09) that seeds this fresh
         * view's aszNavHistory/iNavHistHead. The absolute head/count
         * therefore depends on how many 'dir' commands ran earlier in
         * the whole test binary, not just in this group - assert the
         * relative +1/-1 deltas from a baseline instead of hardcoded
         * absolute values. */
        int iBaselineHead = ptView->iNavHistHead;

        win_evt_send_key(ptWnd, VK_RETURN);
        UC_TEST("[N] (TC-DIR-078) ENTER on '..': history grows by "
                "one entry (iNavHistHead == baseline + 1)",
                ptView->iNavHistHead == iBaselineHead + 1
                && ptView->iNavHistCount == ptView->iNavHistHead + 1);
        win_evt_send_alt_key(ptWnd, VK_LEFT);
        UC_TEST("[N] (TC-DIR-079) ALT+LEFT: history back "
                "(iNavHistHead back to baseline, root path restored)",
                ptView->iNavHistHead == iBaselineHead
                && strstr(ptView->szRootPath, "testdata") != NULL);
        win_evt_send_alt_key(ptWnd, VK_RIGHT);
        UC_TEST("[N] (TC-DIR-080) ALT+RIGHT: history forward "
                "(iNavHistHead == baseline + 1)",
                ptView->iNavHistHead == iBaselineHead + 1);
    }
    /* Go back once more so the remaining assertions use the small,
     * predictable testdata/ fixture again. */
    win_evt_send_alt_key(ptWnd, VK_LEFT);

    /* -- [DIR]59. Sets the window title to 'ST4Ever - Dir: <root path>' (R18) -- */
    /* INTENT[INT-DIR-029 → TC-DIR-095 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * every dir_navigate_to() call (here, the ALT+LEFT above) updates
     * the real Win32 window title via gui_set_title()/dir_update_title -
     * read it back with GetWindowTextA() to confirm it reflects the
     * root path just navigated back to (R18) */
    {
        char szWinTitle[ST_MAX_PATH + 32];
        GetWindowTextA(hNative, szWinTitle, sizeof(szWinTitle));
        UC_TEST("[N] (TC-DIR-095) window title reflects the current "
                "root path after ALT+LEFT ('ST4Ever - Dir: ...testdata')",
                strstr(szWinTitle, "ST4Ever - Dir:") != NULL
                && strstr(szWinTitle, "testdata") != NULL);
    }

    /* -- [DIR]27. Rows are drawn as ".." / "[+/-] dir/" / file name -- */
    /* -- [DIR]24. P11 green background marks the last committed selection -- */
    /* -- [DIR]25. P14 purple background marks multi-selected files -- */
    /* -- [DIR]26. dir_render: blue background marks the keyboard cursor selection -- */
    /* -- [DIR]86. Send all the visible rows to the GUI renderer -- */
    /* -- [DIR]63. Reports whether szPath is currently in the multi-selection set -- */
    /* -- [DIR]72. END scrolls to the last page and selects the last flat entry -- */
    /* -- [SPY]14. Scan the ring buffer for the last FillRectangle spy matching the exact color -- */
    /* -- [SPY]15. Count the number of spies matching FillRectangle exact color -- */
    /* INTENT[INT-DIR-025 → TC-DIR-081...087/101 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * D2D spy (R27) verifies dir_render() actually draws the ".."/
     * directory/file rows with the right text and colour, and the
     * three selection background layers with the right colours */
    UC_INFO("(INT-DIR-025) Spying dir_render() output via D2D spies");
    if (ptD2D != NULL)
    {
        int iTextDD;
        int iTextDir;
        int iTextFile;

        /* Re-establish a known cursor position: the preceding F5/ENTER
         * on ".."/ALT navigation sequence leaves the selection in an
         * unpredictable state - HOME then DOWN deterministically
         * selects flat index 0 (visible_dir). */
        win_D2D_spy_reset(ptD2D);
        win_evt_send_key(ptWnd, VK_HOME);
        win_evt_send_key(ptWnd, VK_DOWN);   /* -> flat idx 0 (visible_dir) */
        win_evt_send_key(ptWnd, VK_SPACE);  /* commits green on visible_dir */
        platform_sleep_ms(WIN_REPAINT_DELAY_MS);

        iTextDD   = win_D2D_spy_find_text("..", ptD2D);
        iTextDir  = win_D2D_spy_find_text("visible_dir", ptD2D);
        iTextFile = win_D2D_spy_find_text("visible.txt", ptD2D);

        UC_TEST("[N] (TC-DIR-081) '..' row text spied", iTextDD >= 0);
        UC_TEST("[N] (TC-DIR-082) directory row text spied "
                "('visible_dir')", iTextDir >= 0);
        if (iTextDir >= 0)
        {
            const win_D2D_spy_draw_text_t *ptSpy =
                (const win_D2D_spy_draw_text_t *)
                win_D2D_get_spy(iTextDir, ptD2D, ST_WIN_D2D_SPY_DT);
            UC_TEST("[N] (TC-DIR-083) directory row shows an expand/"
                    "collapse indicator ('[+]' or '[-]')",
                    ptSpy != NULL
                    && (wcsstr(ptSpy->wcText, L"[+]") != NULL
                    ||  wcsstr(ptSpy->wcText, L"[-]") != NULL));
        }
        else
        {
            TEST_SKIP("[N] (TC-DIR-083) indicator check (no spy found)");
        }
        UC_TEST("[N] (TC-DIR-084) file row text spied ('visible.txt')",
                iTextFile >= 0);

        /* dir_render() draws green (Layer 1) then blue (Layer 3) at the
         * same rectangle, so blue fully covers green on screen even though
         * both fill_rect() calls were spied */
        int iBlueRect = win_D2D_spy_find_fill_rect_color(0.20f, 0.30f, 0.65f,
                                                         1.0f, ptD2D);
        int iGreenRect = win_D2D_spy_find_fill_rect_color(0.04f, 0.28f, 0.10f,
                                                         1.0f, ptD2D);
        const win_D2D_spy_fill_rectangle_t *ptBlueFR =
                              (const win_D2D_spy_fill_rectangle_t *)
                        win_D2D_get_spy(iBlueRect, ptD2D, ST_WIN_D2D_SPY_FR);
        const win_D2D_spy_fill_rectangle_t *ptGreenFR =
                              (const win_D2D_spy_fill_rectangle_t *)
                        win_D2D_get_spy(iGreenRect, ptD2D, ST_WIN_D2D_SPY_FR);
        
        st_bool_t bIsSameRectangle = (ptBlueFR->tRect.fX == ptGreenFR->tRect.fX) &&
                                     (ptBlueFR->tRect.fY == ptGreenFR->tRect.fY) &&
                                     (ptBlueFR->tRect.fW == ptGreenFR->tRect.fW) &&
                                     (ptBlueFR->tRect.fH == ptGreenFR->tRect.fH);

        UC_TEST("[N] (TC-DIR-085) blue cursor layer wins over green "
                "when cursor & selection share the same row",
                iBlueRect >= 0 && iGreenRect >= 0 && iBlueRect > iGreenRect &&
                bIsSameRectangle);

        /* One key up allows the visibility of both green and blue lines. 
         * In that case, both lines have different renderer_rect_t values and
         * blue line is know renderer before the green one */
        win_evt_send_key(ptWnd, VK_UP); /* cursor -> flat idx -1 (..) */
        platform_sleep_ms(WIN_REPAINT_DELAY_MS);

        iBlueRect = win_D2D_spy_find_fill_rect_color(0.20f, 0.30f, 0.65f,
                                                         1.0f, ptD2D);
        iGreenRect = win_D2D_spy_find_fill_rect_color(0.04f, 0.28f, 0.10f,
                                                         1.0f, ptD2D);
        ptBlueFR = (const win_D2D_spy_fill_rectangle_t *)
                        win_D2D_get_spy(iBlueRect, ptD2D, ST_WIN_D2D_SPY_FR);
        ptGreenFR = (const win_D2D_spy_fill_rectangle_t *)
                        win_D2D_get_spy(iGreenRect, ptD2D, ST_WIN_D2D_SPY_FR);
        
        bIsSameRectangle = (ptBlueFR->tRect.fX == ptGreenFR->tRect.fX) &&
                                     (ptBlueFR->tRect.fY == ptGreenFR->tRect.fY) &&
                                     (ptBlueFR->tRect.fW == ptGreenFR->tRect.fW) &&
                                     (ptBlueFR->tRect.fH == ptGreenFR->tRect.fH);

        UC_TEST("[N] (TC-DIR-086) after moving the cursor away, "
                "green and blue mark two distinct rows",
                iBlueRect >= 0 && iGreenRect >= 0 && iBlueRect < iGreenRect &&
                !bIsSameRectangle);

        /* Multi-select visible.txt (purple), then re-spy this layer
         * specifically. CTRL+SPACE only toggles multi-selection for
         * files (dir.c [DIR]16 guards on !bIsDir); the cursor is
         * already on visible.txt (flat idx 1) from the DOWN above. */
        win_evt_send_char(ptWnd, 'H');   /* show hidden files */
        win_evt_send_key(ptWnd, VK_END); /* cursor -> end of list (2nd file) */
        
        UC_TEST("[N] (TC-DIR-101) END selects the last flat entry "
                "(iSelectedFlat == iFlatCount-1)",
                ptView->iSelectedFlat == ptView->iFlatCount - 1);
        
                win_evt_send_ctrl_key(ptWnd, VK_SPACE);  /* Multi-select 2nd text file */
        win_evt_send_key(ptWnd, VK_UP); /* cursor up */
        win_evt_send_ctrl_key(ptWnd, VK_SPACE);  /* Multi-select 1st text file */
        
        win_D2D_spy_reset(ptD2D);
        win_evt_send_key(ptWnd, VK_UP); /* cursor up */
        
        platform_sleep_ms(WIN_REPAINT_DELAY_MS);
        UC_TEST("[N] (TC-DIR-087) purple background layer present "
                "(P14 multi-selection)", 
                 win_D2D_spy_count_fill_rect_color(0.28f, 0.15f, 0.55f, 1.0f, ptD2D) == 2);
    }
    else
    {
        TEST_SKIP("[N] (TC-DIR-081...087) D2D spy checks "
                  "(no D2D context found)");
    }

    /* -- [DIR]40. Adds szPath to the multi-selection set, or removes it if already present -- */
    /* INTENT[INT-DIR-027 → TC-DIR-088...090 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * pressing CTRL+SPACE again on a file already present in the
     * multi-selection set (INT-DIR-018 above only exercised the
     * add path) removes it instead of adding a duplicate; the purple
     * D2D layer follows the updated set on the next repaint */
    if (ptD2D != NULL)
    {
        UC_INFO("(INT-DIR-027) Toggling an already multi-selected file back off");

        /* cursor is on visible_dir (flat idx 1) coming out of INT-DIR-025;
         * DOWN lands on '.hidden_file' (flat idx 2), one of the two files
         * multi-selected above (aszMultiSel[1], added second). The spy
         * ring buffer is reset *after* the DOWN repaint so only the
         * CTRL+SPACE toggle's own repaint is captured below - otherwise
         * the stale (still-2) purple rects from the DOWN repaint would
         * also be counted (win_D2D_spy_count_fill_rect_color scans the
         * whole ring buffer since the last reset, not just the latest
         * paint). */
        win_evt_send_key(ptWnd, VK_DOWN);
        win_D2D_spy_reset(ptD2D);
        win_evt_send_ctrl_key(ptWnd, VK_SPACE);
        platform_sleep_ms(WIN_REPAINT_DELAY_MS);

        UC_TEST("[N] (TC-DIR-088) CTRL+SPACE on an already multi-selected "
                "file removes it (iMultiSelCount == 1)",
                ptView->iMultiSelCount == 1);
        UC_TEST("[N] (TC-DIR-089) remaining multi-selection has "
                "'visible.txt', not '.hidden_file'",
                ptView->iMultiSelCount > 0
                && strstr(ptView->aszMultiSel[0], "visible.txt") != NULL);
        UC_TEST("[N] (TC-DIR-090) purple background count drops to 1",
                win_D2D_spy_count_fill_rect_color(0.28f, 0.15f, 0.55f,
                                                  1.0f, ptD2D) == 1);
    }
    else
    {
        TEST_SKIP("[N] (TC-DIR-088...090) multi-selection removal "
                  "(no D2D context found)");
    }

    /* -- [DIR]19. ESCAPE requests a non-blocking window close (P9) -- */
    /* -- [DIR]76. Dir GUI react on GUI_EVT_CLOSE and release the renderer -- */
    /* -- [GUI]12. gui_is_window_open: expose bOpen for owner-side self-close detection -- */
    /* -- [LINE]24. Reap any view whose window self-closed since the last command -- */
    /* INTENT[INT-DIR-026 → TC-DIR-091,092 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * ESCAPE requests a non-blocking close (P9): WM_CLOSE/WM_DESTROY
     * drive GUI_EVT_CLOSE, which destroys the D2D renderer right away
     * (dir_event_callback), but ptLineCtx->ptDirView
     * itself stays a valid (non-NULL) pointer until the console notices
     * the self-close and finishes the teardown - line_reap_closed_views()
     * runs at the top of every dispatched command, so the very next
     * console command reaps it. */
    UC_INFO("(INT-DIR-026) ESCAPE closes the window");
    win_evt_send_key(ptWnd, VK_ESCAPE);
    platform_sleep_ms(100);

    bWndStillOpen = ST_TRUE;
    gui_is_window_open(ptView->hWnd, &bWndStillOpen);
    UC_TEST("[N] (TC-DIR-091) ESC destroys the native window right away "
            "(gui_is_window_open == FALSE)", bWndStillOpen == ST_FALSE);

    /* script line 5: "where" - any command ticks line_dispatch(), which
     * reaps the self-closed view before doing anything else. */
    line_run();
    UC_TEST("[N] (TC-DIR-092) the next console command reaps the view: "
            "ptLineCtx->ptDirView is now NULL",
            ptLineCtx->ptDirView == NULL);

    /*************************************************************************/
    // Epilogue of test script run
    // R26: one more line_run() call past the last physical line closes
    // the script file and resets bDebugSteps automatically.
    line_run();   // Silently run to complete the debugging steps
    ptLineCtx->bQuiet = ST_FALSE;   // Reset on-line info messages
    //
    // Epilogue of test script run
    /*************************************************************************/
    
    ptGUICtx->bActiveSpies = ST_FALSE;
}

#else /* !ST_PLATFORM_WINDOWS */

static void uc04_test_window_interaction(void)
{
    printf("\n--- Test group 4: real window keyboard/mouse + D2D spy ---\n");
    TEST_SKIP("[N] (TC-DIR-033...101) window interaction group "
              "(Win32-only: SendMessageA/keybd_event/D2D spy)");
}

#endif /* ST_PLATFORM_WINDOWS */

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 *
 * Every [DIR]N tag in src/dir.c is either (a) recopied inline above,
 * upstream of the INTENT[...] block whose test exercises it, or (b)
 * listed here with the reason no use_case_*.c test can reach it. This
 * keeps dir.c's tag coverage complete (100% analyzed) even though it
 * is not 100% test-reachable - some blocks are unreachable by design
 * (defensive guards on internal-only call paths, OS-boundary edge
 * cases, or fault-injection paths this project's test techniques
 * (R23-R28) have no way to trigger).
 *
 * Group A - "always-valid caller" guards: every one of these NULL/
 * bounds checks protects against an argument no call site in dir.c
 * can ever pass, because the sole caller(s) already guarantee the
 * value is valid before calling. Forcing the bad value in a test
 * would require the R24 "white-box field injection" technique on a
 * *pointer parameter of a static function* - not possible from a
 * separate test binary that only links against dir.o's public API
 * (dir_open/dir_close). Verified by inspection of every call site:
 *   [DIR]46 (dir_node_load_children: path-too-long skip) - no test
 *     fixture path comes close to ST_MAX_PATH; would require an
 *     artificially deep directory tree with no functional value.
 *   [DIR]47 (dir_flat_rebuild: DIR_FLAT_MAX bounds skip) - reaching
 *     4096 flat entries would require an unrealistic test fixture,
 *     same rationale as [DIR]46.
 *   [DIR]85 (dir_toggle_multi_sel: DIR_MULTI_SEL_MAX bounds skip) -
 *     reaching 16 simultaneously multi-selected files would need a
 *     fixture larger than any existing one plus 16 CTRL+SPACE
 *     injections just to exercise this one guard; same rationale as
 *     [DIR]46/[DIR]47 (fixture cost disproportionate to the value).
 *   [DIR]48 (dir_node_load_children: NULL ptNode guard) - every call
 *     site (dir_open, dir_navigate_to, dir_activate_sel,
 *     dir_handle_key RIGHT, dir_reexpand_path) checks its node is
 *     non-NULL immediately before calling.
 *   [DIR]51 (dir_collect_expanded: NULL/bounds guard) - the only
 *     caller (dir_refresh_tree) passes ptView->ptRoot (guarded),
 *     the static aaszExpanded[] array, &iExpCount and the compile-time
 *     constant DIR_REFRESH_MAX_EXP (256); the recursive self-call
 *     only ever passes an already-non-NULL ptChild from a checked
 *     loop.
 *   [DIR]53 (dir_reexpand_path: NULL ptRoot/szPath guard) - the only
 *     caller (dir_refresh_tree, Phase 3) passes ptView->ptRoot
 *     (guarded) and aaszExpanded[iIdx] (a valid string written by
 *     dir_collect_expanded in Phase 1).
 *   [DIR]60 (dir_scroll_to_sel: NULL ptView guard) - ptView already
 *     non-NULL by ensured by current callers.
 *   [DIR]79 (dir_compute_visible_rows: NULL ptView guard) - every
 *     call site (dir_compute_max_scrollable_rows, dir_scroll_to_sel,
 *     dir_render, dir_handle_key) passes the view's own ptView,
 *     already non-NULL for the lifetime of an open window.
 *   [DIR]81 (dir_compute_max_scrollable_rows: NULL ptView guard) -
 *     same reasoning as [DIR]79; its two callers
 *     (dir_scroll_clamp_min_max, dir_handle_key END) both pass an
 *     already-valid ptView.
 *   [DIR]83 (dir_scroll_clamp_min_max: NULL ptView guard) - same
 *     reasoning as [DIR]79; all three callers (dir_scroll_to_sel,
 *     dir_handle_key PAGE_UP/PAGE_DOWN, dir_handle_scroll) pass an
 *     already-valid ptView.
 *
 * Group B - the dead "iSelectedFlat == -2" sentinel: dir_open()
 * always initializes iSelectedFlat to -1 (".." selected by default,
 * dir.c ~line 1624), and no code path anywhere in dir.c ever assigns
 * -2 to it. The three defensive branches that check for it are
 * unreachable in the current implementation:
 *   [DIR]64 (dir_activate_sel: -2 -> no-op)
 *   [DIR]67 (dir_handle_key UP: -2 -> jump to last entry)
 *   [DIR]68 (dir_handle_key DOWN: -2 -> jump to "..")
 * (-2 appears to be a reserved "nothing selected yet" state from an
 * earlier design where the initial selection could be unset; P59's
 * future context-menu work may reintroduce a real path to -2, at
 * which point these three tags become testable and should move out
 * of this section.)
 *
 * Group C - the "iCellH <= 0" defensive guards: iCellH is initialized
 * to 20 by dir_open() (before any window is even shown) and is only
 * ever overwritten by real, positive font metrics on the first
 * GUI_EVT_PAINT (renderer_get_font_metrics always returns a positive
 * cell height for a live D2D text format). No test path leaves
 * iCellH <= 0 while any of these functions can be invoked:
 *   [DIR]66 (dir_handle_key)
 *   [DIR]73 (dir_handle_click)
 *
 * Group D - fault-injection / OS-boundary paths, each requiring
 * infrastructure this test binary does not have:
 *   [DIR]58 (dir_get_parent_path: drive-root "C:\" / Unix-root "/"
 *     special cases) - only reachable by navigating all the way up
 *     to the real filesystem root. UC04's fixtures live several
 *     levels under the project root; deliberately walking ".." until
 *     C:\ is reached would touch real drive boundaries outside the
 *     repo and adds no coverage value proportional to the risk.
 *   [DIR]65 (dir_render: hRenderer == NULL) - only reachable if
 *     renderer_create() fails (Direct2D device creation failure).
 *     This project has no D2D fault-injection hook (see R27's scope
 *     note: the D2D spy captures successful calls, it does not fake
 *     failures), so this path cannot be forced from a test.
 *   [DIR]75 (dir_event_callback: NULL ptEvent/pUserCtx guard) - this
 *     callback is only ever invoked by win_gui.c's real WndProc with
 *     a fully populated gui_event_t and the pUserCtx set at
 *     gui_open_window() time; there is no public way to invoke it
 *     with a NULL argument.
 *   [DIR]77 (dir_event_callback: default/unhandled event type) - the
 *     GUI backend only ever emits the event types already handled
 *     explicitly (PAINT/RESIZE/KEY_DOWN/MOUSE_DOWN/SCROLL/CLOSE); no
 *     test can synthesize an out-of-range gui_evt_t value without
 *     bypassing the public event queue entirely.
 * ------------------------------------------------------------------ */

/* ------------------------------------------------------------------
 * main
 * ------------------------------------------------------------------ */

int main(void)
{
    char *args[] = {"UC04"};

    printf("\n");
    printf("================================================================\n");
    printf(" UC4 - dir.c directory tree view + `dir` console command\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC4) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc04_test_lifecycle();
        uc04_test_hidden_filter();
        uc04_test_console_dispatch();
        uc04_test_window_interaction();
    }
    else
    {
        printf("  [SKIP] (UC4) ST_MAIN_CTX Object Check failed\n\n");
    }

    line_context_t* ptLine = (line_context_t*)ptCtx->ptConsoleCtx;
    UC_CHECK_OBJ(ptLine, ST_LINE_CTX);
    if (gIsObject)
    {
        dir_context_t*  ptDir  = (dir_context_t*) ptLine->ptDirCtx;
        UC_CHECK_OBJ(ptDir, ST_DIR_CTX);
        if (gIsObject)
        {
            printf("\n--> Mem Bytes allocated = %d\n", ptDir->uiAllocObjs[ST_DIR_NODE_T]);
            printf("\n--> Mem Bytes freed = %d\n", ptDir->uiFreeObjs[ST_DIR_NODE_T]);
        } else printf("\n[ERROR] PtDir is not a correct object (%p)\n", (void*)ptDir); 
    } else printf("\n[ERROR] PtLine is not a correct object (%p)\n", (void*)ptLine);

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC4 PASSED - 0 failures\n");
    }
    else
    {
        printf(" UC4 FAILED - %d failure(s)\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails > 0) ? 1 : 0;
}
