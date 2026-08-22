/*
 * use_case_05.c - line.c campaign Groups A/C/D/E/F/G: history (dispatch-
 *                  only, see 2026-07-25 API-visibility note below), colors,
 *                  selected-path accessor, low-level parser (line_trim/
 *                  line_next_token_unescape/line_parse_cmd), simple command
 *                  handlers (help/quit/where/info), the dispatch core
 *                  (line_dispatch()) and the prompt-rendering helpers
 *                  (line_build_prompt/line_redraw/line_shortcut - entirely
 *                  rationale-only, see below), script execution mechanism;
 *                  Group B (completion) is rationale-only, no longer
 *                  reachable from a test binary; + Group CON-1: console.c
 *                  raw-input layer (win_console.c).
 *
 * Migration note (2026-07-25): this file used to hold the original
 * UC5 checks (trace view level/clear, console title, TAB via command
 * table, history dispatch, shutdown) written against a stale line.c
 * API (line_shutdown() with a context argument that no longer exists).
 * It was not part of `make tests` (Makefile UC_FILES temp guard).
 * Rewritten from scratch as the first R23-R28 tagging pass on line.c
 * (CLAUDE.md R23-R28, "pivot module" campaign):
 *   - trace_get/set_view_level and trace_clear are dropped here - they
 *     are already tagged ([TRACE]19-23) and 100% tested via
 *     use_case_02.c (UC02 TRACE migration). No loss, just relocated.
 *   - line_update_console_title() / TAB common-prefix / line_shutdown()
 *     are deferred to a future LINE campaign pass once tagged - they are
 *     not part of Groups A/B/C/D/E/F/G.
 * Absorbs and fully retires two legacy (pre-R23, never in `make tests`)
 * files:
 *   - use_case_04_3.c: test_history/test_history_wrap/
 *     test_history_persist, test_complete_cmd/test_complete_path,
 *     test_colors, test_selected_accessor, test_script (+ its
 *     write_test_script() helper, superseded by the UC_SCRIPT_* macros).
 *   - use_case_04_2.c: test_key_constants, test_read_key_null,
 *     test_restore_idempotent, test_set_restore_roundtrip (console.c,
 *     not line.c - Group CON-1, a separate module, ported here purely to
 *     let the file disappear) + its test_manual_editor() TEST_MANUAL
 *     block, merged into Group CON-1's manual block alongside 04_3.c's own
 *     TAB/history-nav/prompt manual checks (all still gated on Group
 *     D/E/F line.c work not yet done).
 * Both files are deleted in this same change - mirrors use_case_04_4.c's
 * full retirement after its content was absorbed into use_case_02.c.
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-xxx-NNN -> TC-xxx-NNN -> REQ-xxx-NNN -> UFR-xxx-NNN]
 *
 * Numbering convention (2026-07-25, Tonton Marcel): INT-CON-* / TC-CON-*
 * ids continue strictly in the order files complete their R23/R24/R25
 * migration (use_case_00.c -> ... -> use_case_05.c -> ...). Ids already
 * present in not-yet-migrated files (use_case_06.c onward, incl.
 * use_case_20A.c/24E.c/24G.c which keep Group I's line.c coverage for
 * now - see [[test-tagging-campaign]] memory) are not authoritative and
 * are NOT used as a base to continue from; they will be renumbered in
 * sequence when their own file's turn comes.
 *
 * TEST MATRIX - UC5 (line.c Groups A/C/D/E/G + console.c Group CON-1;
 *                     Group B is rationale-only, see below):
 *   [N] Nominal    : 37 tests - line_cmd_history() dispatch (empty/
 *                    default/clamped/ring-cap, via log inspection);
 *                    'colors on/off'/toggle dispatch (via bColors field
 *                    read); selected-path set/get round-trip; ragged
 *                    whitespace/tabs and blank-line dispatch, escaped-
 *                    space path (BUG-03), unknown command, short command
 *                    name (line_trim/line_next_token_unescape/
 *                    line_parse_cmd); help/quit/where/info dispatch (log
 *                    inspection + bRunning field read); script full-run/
 *                    debug-step modes + nested 'script' command;
 *                    console_restore() idempotency + CON_KEY_* constant
 *                    sanity.
 *   [R] Robustness :  8 tests - invalid 'history' count arg, unknown
 *                    'colors' arg, set/get_selected on an uninitialized
 *                    context (restored immediately after), line_run()
 *                    against a missing script file,
 *                    console_read_key(NULL)/no-raw-mode-active.
 *   [S] Skipped    : 15 tests - run `make manual UC=05` (raw terminal
 *                    typing/cursor/history/TAB/prompt, all interactive).
 *
 * Test groups:
 *   Group A: line_cmd_history() dispatch (R26) + log inspection -
 *            line_history_add() itself is rationale-only (see below)
 *   Group B: NONE - line_complete_cmd_query()/path_query() are
 *            rationale-only in their entirety (see below); no test
 *            function, purely documented as unreachable
 *   Group C: 'colors' dispatch (R26) + white-box field read + the
 *            genuinely-public line_set/get_selected accessor
 *   Group D: line_trim()/line_next_token_unescape()/line_parse_cmd() -
 *            the low-level parser, driven exclusively through R26
 *            dispatch (whitespace/tab handling, BUG-03 escaped-space
 *            regression via 'dir --select', unknown command, short
 *            command name matching)
 *   Group E: line_cmd_help()/line_cmd_quit()/line_cmd_where()/
 *            line_cmd_info() (R26 dispatch + log inspection); 'colors'
 *            and 'history' are also nominally part of Group E in the
 *            campaign table but already covered by Groups A/C
 *   Group F: line_dispatch() - its own NULL/not-running/out-of-range/
 *            NULL-handler guards are rationale-only (see below), its
 *            CMD_NONE/CMD_UNKNOWN branches and handler-call step are
 *            retroactively cited in Groups D/E (already exercised by
 *            every dispatch test in this file); line_build_prompt()/
 *            line_redraw()/line_shortcut() are entirely rationale-only
 *            (P72 gap, same as Group B) - no test function of their own
 *   Group G: line_exec_script(_line)/line_cmd_script (full-run,
 *            debug-step, nested "script <file>" command)
 *   Group CON-1: console.c raw-input layer (console_set_raw/restore/
 *            read_key, CON_KEY_* constants) + all manual/interactive
 *            checks carried over from use_case_04_2.c/use_case_04_3.c
 *
 * 2026-07-25 API-visibility rework (CLAUDE.md P72 arbitrage): line_history_
 * add/count/get/save/load and line_complete_cmd_query/path_query were
 * demoted from public (line.h) to `static` (line.c only) - they had no
 * caller outside line.c, and being in line.h had biased test design
 * toward direct API calls instead of grey-box dispatch (R26) or white-box
 * field access. line_history_clear() had no caller at all and was
 * deleted outright. line_set/get_colors stayed `static` too but gained a
 * real caller (line_cmd_colors() now calls them instead of touching
 * bColors directly). See the rationale section below for exactly which
 * tags this makes unreachable, and [[test-tagging-campaign]] memory for
 * the full analysis.
 *
 * Exit code: 0 = all tests passed, 1 = one or more failures.
 */

#include "use_cases.h"
#include <sys/stat.h>
#ifdef ST_PLATFORM_WINDOWS
#   include <direct.h>  /* _mkdir (MinGW/Win32) */
#endif

int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

#define UC05_DIR         "use_cases/UC05"

/*
 * uc05_make_testdata() - Create the small scratch dir this file needs
 * (dispatch script files written on the fly by uc05_dispatch()).
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc05_make_testdata(void)
{
#ifdef ST_PLATFORM_WINDOWS
    (void)_mkdir(UC05_DIR);
#else
    (void)mkdir(UC05_DIR, 0755);
#endif
}

/* Log-file inspection helper: true if ANY line written to TRACE_LOGFILE
 * since the previous call contains both szTag and szContent (not just
 * the very last line - line_exec_script() itself appends a "script ...
 * complete" LOG_INFO right after dispatching, so the message under test
 * is often not literally the last line by the time this runs). Used to
 * verify line_print_msg()/line_print_warning()'s output once bQuiet
 * redirects them to LOG_INFO()/LOG_ERROR() instead of printf(). Always
 * advances the checkpoint to the current EOF, matched or not, so a
 * later check never re-matches an older line. */
static int g_uc05_log_last_line = 0;

static int uc05_check_last_log_entry(const char *szTag,
                                      const char *szContent)
{
    FILE *pFile;
    int   iLine  = 0;
    int   bFound = 0;
    char  szLine[TRACE_VIEW_LINE_LEN];

    if (szTag == NULL || szContent == NULL)
    {
        return 0;
    }

    pFile = fopen(TRACE_LOGFILE, "r");
    if (pFile == NULL)
    {
        return 0;
    }

    while (fgets(szLine, (int)sizeof(szLine), pFile) != NULL)
    {
        iLine++;
        if (iLine > g_uc05_log_last_line
        &&  strstr(szLine, szTag)     != NULL
        &&  strstr(szLine, szContent) != NULL)
        {
            bFound = 1;
        }
    }

    g_uc05_log_last_line = iLine;

    fclose(pFile);
    return bFound;
}

/*
 * uc05_dispatch() - R26 grey-box helper: write a single command line to
 * a scratch script file and run it through the real line_run()/
 * line_dispatch() path (full-run mode, activated via line_run() -
 * "grey box", not a direct call to any static line.c function).
 *
 * Parameters:
 *   ptLineCtx [in] : console context (ptCtx->ptConsoleCtx).
 *   szCmdLine [in] : command text, without trailing newline.
 *
 * Returns:
 *   Void
 */
static void uc05_dispatch(line_context_t *ptLineCtx, const char *szCmdLine)
{
    char  szPath[ST_MAX_PATH];
    FILE *pF;

    UC_SCRIPT_CREATE(szPath, sizeof(szPath), UC05_DIR "/dispatch.txt", pF);
    if (pF != NULL)
    {
        fprintf(pF, "%s\n", szCmdLine);
    }
    UC_SCRIPT_CLOSE(pF);

    strncpy(ptLineCtx->szScriptFile, szPath, ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';
    line_run();
    ptLineCtx->szScriptFile[0] = '\0';
}

/*
 * uc05_history_seed() - White-box test SETUP helper: write a command
 * directly into the history ring, replicating only the storage half of
 * line_history_add()'s bookkeeping (advance head, cap count at
 * LINE_HISTORY_MAX) - NOT its NULL/empty/duplicate guard logic. This is
 * fixture setup, not a verification of line_history_add() itself, which
 * has no reachable caller from this test binary (see the rationale
 * section below for [LINE]25-28).
 *
 * Parameters:
 *   ptLineCtx [in] : console context (ptCtx->ptConsoleCtx).
 *   szCmd     [in] : command string to push.
 *
 * Returns:
 *   Void
 */
static void uc05_history_seed(line_context_t *ptLineCtx, const char *szCmd)
{
    strncpy(ptLineCtx->aHistory[ptLineCtx->iHistHead], szCmd,
            ST_MAX_CMD - 1);
    ptLineCtx->aHistory[ptLineCtx->iHistHead][ST_MAX_CMD - 1] = '\0';
    ptLineCtx->iHistHead = (ptLineCtx->iHistHead + 1) % LINE_HISTORY_MAX;
    if (ptLineCtx->iHistCount < LINE_HISTORY_MAX)
    {
        ptLineCtx->iHistCount++;
    }
}

/*
 * uc05_test_history() - Group A: line_cmd_history() (dispatchable
 * "history"/"history N" command) exercises line_history_count()/
 * line_history_get() end-to-end via R26 grey-box dispatch
 * (uc05_dispatch()) + log inspection (bQuiet redirects
 * line_print_msg()/line_print_warning() to LOG_INFO()/LOG_ERROR()).
 * Ring state is seeded via uc05_history_seed() (white-box field
 * writes) since line_history_add() itself has no reachable caller
 * outside the interactive line_read_rich() loop.
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]74. Invalid count argument warns and returns without listing --
 *   -- [LINE]75. Empty history prints a placeholder instead of a list --
 *   -- [LINE]76. Clamp count to available entries, list virtual index range --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc05_test_history(void)
{
    line_context_t *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    int              iIdx;
    char             szCmd[ST_MAX_CMD];

    printf("\n--- Group A: line_cmd_history() dispatch (R26 + log) ---\n");

    ptLineCtx->iHistCount = 0;
    ptLineCtx->iHistHead  = 0;
    ptLineCtx->bQuiet     = ST_TRUE;

    /* -- [LINE]75. Empty history prints a placeholder instead of a list -- */
    /* INTENT[INT-CON-004 -> TC-CON-011 -> REQ-CON-019 -> UFR-CON-007]:
     * dispatching "history" against an empty ring logs "(no history)"
     * instead of listing anything - line_history_count() reads 0. */
    UC_INFO("(INT-CON-004) Dispatching 'history' against an empty ring");
    uc05_dispatch(ptLineCtx, "history");
    UC_TEST("[N] (TC-CON-011) empty history logs '(no history)'",
            uc05_check_last_log_entry("[INF ]", "(no history)"));

    uc05_history_seed(ptLineCtx, "help");
    uc05_history_seed(ptLineCtx, "dir src");
    uc05_history_seed(ptLineCtx, "trace on");

    /* -- [LINE]76. Clamp count to available entries, list virtual index range -- */
    /* INTENT[INT-CON-005 -> TC-CON-012...013 -> REQ-CON-019 -> UFR-CON-007]:
     * "history" (default N=10) clamps to the actual count; "history 2"
     * clamps to the requested count - both paths call
     * line_history_get() once per listed entry (success path only, no
     * NULL/out-of-range - see rationale for [LINE]29/30). */
    UC_INFO("(INT-CON-005) Dispatching 'history' and 'history 2' on a "
            "3-entry ring");
    uc05_dispatch(ptLineCtx, "history");
    UC_TEST("[N] (TC-CON-012) default 'history' displays all 3/3 entries",
            uc05_check_last_log_entry(
                "[INF ]", "history: displayed 3/3 entries"));

    uc05_dispatch(ptLineCtx, "history 2");
    UC_TEST("[N] (TC-CON-013) 'history 2' clamps to the requested count",
            uc05_check_last_log_entry(
                "[INF ]", "history: displayed 2/3 entries"));

    /* -- [LINE]74. Invalid count argument warns and returns without listing -- */
    /* INTENT[INT-CON-006 -> TC-CON-014 -> REQ-CON-019 -> UFR-CON-007]:
     * a non-numeric/non-positive count argument is rejected with a
     * warning, without touching the ring or crashing. */
    UC_INFO("(INT-CON-006) Dispatching 'history abc' (non-numeric count)");
    uc05_dispatch(ptLineCtx, "history abc");
    UC_TEST("[R] (TC-CON-014) 'history abc' logs an invalid-count warning",
            uc05_check_last_log_entry(
                "[ERR ]", "history: invalid count 'abc'"));

    /* -- [LINE]76. Clamp count to available entries, list virtual index range -- */
    /* INTENT[INT-CON-007 -> TC-CON-015 -> REQ-CON-019 -> UFR-CON-007]:
     * ring-cap sanity beyond LINE_HISTORY_MAX: seeded (not added, via
     * uc05_history_seed() test-side replica - not line_history_add()
     * itself, see rationale for [LINE]25-28) past the cap; the
     * subsequent dispatch confirms line_history_count() reads the
     * capped value through the real line_cmd_history() path. */
    UC_INFO("(INT-CON-007) Seeding LINE_HISTORY_MAX+4 entries, then "
            "dispatching 'history'");
    ptLineCtx->iHistCount = 0;
    ptLineCtx->iHistHead  = 0;
    for (iIdx = 0; iIdx < LINE_HISTORY_MAX + 4; iIdx++)
    {
        snprintf(szCmd, sizeof(szCmd), "cmd%d", iIdx);
        uc05_history_seed(ptLineCtx, szCmd);
    }
    uc05_dispatch(ptLineCtx, "history");
    UC_TEST("[N] (TC-CON-015) count caps at LINE_HISTORY_MAX after "
            "seeding past it",
            uc05_check_last_log_entry(
                "[INF ]", "history: displayed 10/64 entries"));

    ptLineCtx->bQuiet     = ST_FALSE;
    ptLineCtx->iHistCount = 0;
    ptLineCtx->iHistHead  = 0;
}

/*
 * uc05_test_colors_and_selected() - Group C: line_cmd_colors() dispatch
 * (R26 grey-box) exercises line_set_colors()/line_get_colors() end-to-
 * end, verified via white-box read of ptLineCtx->bColors; plus the
 * thread-safe line_set/get_selected accessor (genuinely public - called
 * from src/dir.c).
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]45. Store the ANSI color-output flag --
 *   -- [LINE]46. Return the current ANSI color-output flag --
 *   -- [LINE]67. No argument: toggle the current state --
 *   -- [LINE]68. Extra arguments beyond the first are warned about, not fatal --
 *   -- [LINE]69. 'colors on'/'colors off' force the state; unknown arg only warns --
 *   -- [LINE]47. Do not execute if line is not initialized --
 *   -- [LINE]48. Mutex-protected set: NULL clears, else copies (bounded) --
 *   -- [LINE]49. Reject a NULL/zero-length output buffer --
 *   -- [LINE]50. Do not execute if line is not initialized --
 *   -- [LINE]51. Mutex-protected read: copy szSelected into caller buffer --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc05_test_colors_and_selected(void)
{
    line_context_t *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    char             szBuf[ST_MAX_PATH];

    printf("\n--- Group C: 'colors' dispatch + selected accessor ---\n");

    /* -- [LINE]67. No argument: toggle the current state -- */
    /* -- [LINE]45. Store the ANSI color-output flag -- */
    /* -- [LINE]46. Return the current ANSI color-output flag -- */
    /* INTENT[INT-CON-008 -> TC-CON-016...018 -> REQ-CON-021 -> UFR-CON-047]:
     * dispatching 'colors on'/'colors off' forces line_set_colors();
     * plain 'colors' toggles it - line_get_colors() (read via
     * ptLineCtx->bColors, since both are static) reflects it exactly. */
    UC_INFO("(INT-CON-008) Dispatching 'colors on'/'colors off'/'colors'");
    uc05_dispatch(ptLineCtx, "colors on");
    UC_TEST("[N] (TC-CON-016) colors ON after 'colors on'",
            ptLineCtx->bColors == ST_TRUE);
    uc05_dispatch(ptLineCtx, "colors off");
    UC_TEST("[N] (TC-CON-017) colors OFF after 'colors off'",
            ptLineCtx->bColors == ST_FALSE);
    uc05_dispatch(ptLineCtx, "colors");
    UC_TEST("[N] (TC-CON-018) plain 'colors' toggles ON again",
            ptLineCtx->bColors == ST_TRUE);

    /* -- [LINE]69. 'colors on'/'colors off' force the state; unknown arg only warns -- */
    /* INTENT[INT-CON-009 -> TC-CON-019 -> REQ-CON-021 -> UFR-CON-047]:
     * an unknown argument ('colors xyz') is warned about and leaves
     * bColors untouched. */
    UC_INFO("(INT-CON-009) Dispatching 'colors xyz' (unknown argument)");
    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "colors xyz");
    UC_TEST("[R] (TC-CON-019) 'colors xyz' warns and leaves state "
            "untouched",
            uc05_check_last_log_entry(
                "[ERR ]", "colors: unknown argument 'xyz'")
            && ptLineCtx->bColors == ST_TRUE);
    ptLineCtx->bQuiet = ST_FALSE;

    /* -- [LINE]68. Extra arguments beyond the first are warned about, not fatal -- */
    /* INTENT[INT-CON-010 -> TC-CON-020 -> REQ-CON-021 -> UFR-CON-047]:
     * extra arguments after 'colors on'/'colors off' are warned about
     * but do not block the state change from applying. */
    UC_INFO("(INT-CON-010) Dispatching 'colors on extra' (extra argument)");
    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "colors on extra");
    UC_TEST("[N] (TC-CON-020) 'colors on extra' warns but still applies",
            uc05_check_last_log_entry(
                "[ERR ]", "colors: ignoring extra arguments after 'on'")
            && ptLineCtx->bColors == ST_TRUE);
    ptLineCtx->bQuiet = ST_FALSE;

    /* -- [LINE]48. Mutex-protected set: NULL clears, else copies (bounded) -- */
    /* -- [LINE]51. Mutex-protected read: copy szSelected into caller buffer -- */
    /* INTENT[INT-CON-011 -> TC-CON-021...029 -> REQ-CON-023 -> UFR-DIR-002]:
     * line_set_selected()/line_get_selected() round-trip a path under
     * ptSelectedMutex; NULL clears the selection back to empty. */
    UC_INFO("(INT-CON-011) set_selected/get_selected round-trip "
            "(baseline, a path, clear)");
    UC_CHECK("(TC-CON-021) [Chk] set_selected(NULL) baseline",
             line_set_selected(NULL));
    UC_CHECK("(TC-CON-022) [Chk] get_selected baseline",
             line_get_selected(szBuf, sizeof(szBuf)));
    UC_TEST("[N] (TC-CON-023) selected empty after baseline clear",
            szBuf[0] == '\0');

    UC_CHECK("(TC-CON-024) [Chk] set_selected('/tmp/hello.prg')",
             line_set_selected("/tmp/hello.prg"));
    UC_CHECK("(TC-CON-025) [Chk] get_selected",
             line_get_selected(szBuf, sizeof(szBuf)));
    UC_TEST("[N] (TC-CON-026) retrieved path matches",
            strcmp(szBuf, "/tmp/hello.prg") == 0);

    UC_CHECK("(TC-CON-027) [Chk] set_selected(NULL) clears",
             line_set_selected(NULL));
    UC_CHECK("(TC-CON-028) [Chk] get_selected after clear",
             line_get_selected(szBuf, sizeof(szBuf)));
    UC_TEST("[N] (TC-CON-029) selected empty after NULL set",
            szBuf[0] == '\0');

    /* -- [LINE]47. Do not execute if line is not initialized -- */
    /* -- [LINE]49. Reject a NULL/zero-length output buffer -- */
    /* -- [LINE]50. Do not execute if line is not initialized -- */
    /* INTENT[INT-CON-012 -> TC-CON-030...032 -> REQ-CON-023 -> UFR-DIR-002]:
     * set_selected()/get_selected() refuse to run once bRunning is
     * FALSE, and get_selected() refuses a NULL output buffer.
     * bRunning is restored immediately after (R24/R25: never leave a
     * forced field un-restored for the next test group). */
    UC_INFO("(INT-CON-012) set_selected/get_selected on an uninitialized "
            "context");
    ptLineCtx->bRunning = ST_FALSE;
    UC_TEST("[R] (TC-CON-030) set_selected() on uninitialized ctx -> ST_ERROR",
            line_set_selected("/tmp/x") == ST_ERROR);
    UC_TEST("[R] (TC-CON-031) get_selected() on uninitialized ctx -> ST_ERROR",
            line_get_selected(szBuf, sizeof(szBuf)) == ST_ERROR);
    ptLineCtx->bRunning = ST_TRUE;

    UC_TEST("[R] (TC-CON-032) get_selected(NULL buf) -> ST_ERROR",
            line_get_selected(NULL, sizeof(szBuf)) == ST_ERROR);

    /* Leave the accessor clean for any test that runs after this group */
    line_set_selected(NULL);
}

/*
 * uc05_test_parsing() - Group D: line_trim()/line_next_token_unescape()/
 * line_parse_cmd() - the low-level parser underneath every dispatched
 * command. All three are `static` with no line.h declaration and no
 * direct caller from this binary, so they are driven exclusively through
 * uc05_dispatch()'s real line_run()->line_exec_script_line()->
 * line_parse_cmd()->line_dispatch() path (R26 grey-box), the same vehicle
 * every other Group already uses - this group targets the parser's own
 * edge cases (whitespace/tab handling, backslash-escaping, unknown
 * commands) rather than any one command's business logic.
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]95. Skip leading whitespace --
 *   -- [LINE]97. Cut trailing whitespace --
 *   -- [LINE]98. Shift the trimmed text to the buffer start --
 *   -- [LINE]99. Skip leading whitespace --
 *   -- [LINE]100. End of buffer: no more tokens --
 *   -- [LINE]102. Unescaped whitespace ends the token --
 *   -- [LINE]103. Token ran to end of buffer: terminate it here --
 *   -- [LINE]106. Copy the raw line, then a trimmed working copy --
 *   -- [LINE]108. Tokenize the trimmed line into argv[]/argc --
 *   -- [LINE]96. All-whitespace input: result is an empty string --
 *   -- [LINE]107. Blank line (after trim): CMD_NONE, no tokens --
 *   -- [LINE]101. Escaped space/tab/paren: copy the char literally --
 *   -- [LINE]105. Reset the output struct and default to CMD_UNKNOWN --
 *   -- [LINE]110. Match argv[0] against the full/short command table --
 *   -- [LINE]111. No match: leave eCmd as CMD_UNKNOWN --
 *   -- [LINE]133. CMD_NONE (blank input): silently do nothing --
 *   -- [LINE]134. CMD_UNKNOWN: warn and log, do not treat as fatal --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc05_test_parsing(void)
{
    line_context_t *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    char             szBuf[ST_MAX_PATH];
    FILE            *pF;

    printf("\n--- Group D: line_trim / line_next_token_unescape / "
           "line_parse_cmd ---\n");

    /* -- [LINE]95. Skip leading whitespace -- */
    /* -- [LINE]97. Cut trailing whitespace -- */
    /* -- [LINE]98. Shift the trimmed text to the buffer start -- */
    /* -- [LINE]99. Skip leading whitespace -- */
    /* -- [LINE]100. End of buffer: no more tokens -- */
    /* -- [LINE]102. Unescaped whitespace ends the token -- */
    /* -- [LINE]103. Token ran to end of buffer: terminate it here -- */
    /* -- [LINE]106. Copy the raw line, then a trimmed working copy -- */
    /* -- [LINE]108. Tokenize the trimmed line into argv[]/argc -- */
    /* INTENT[INT-CON-021 -> TC-CON-052 -> REQ-CON-020 -> UFR-CON-047]:
     * a command line surrounded by leading/trailing tabs and spaces, with
     * a tab used as the inter-token separator instead of a space, still
     * dispatches exactly as if it had been typed cleanly - line_trim()
     * and line_next_token_unescape() both treat ' ' and '\t' the same
     * way. */
    UC_INFO("(INT-CON-021) Dispatching a command wrapped in leading/"
            "trailing tabs and spaces, with a tab as the token separator");
    ptLineCtx->bColors = ST_FALSE;
    uc05_dispatch(ptLineCtx, "\t  colors\ton\t ");
    UC_TEST("[N] (TC-CON-052) ragged whitespace/tabs around and inside "
            "the line do not confuse the tokenizer",
            ptLineCtx->bColors == ST_TRUE);

    /* -- [LINE]96. All-whitespace input: result is an empty string -- */
    /* -- [LINE]107. Blank line (after trim): CMD_NONE, no tokens -- */
    /* -- [LINE]133. CMD_NONE (blank input): silently do nothing -- */
    /* INTENT[INT-CON-022 -> TC-CON-053...054 -> REQ-CON-020 -> UFR-CON-047]:
     * a script line made of only spaces/tabs is not an empty line at the
     * line_exec_script_line() level ([LINE]53 only skips a truly empty
     * line or a '#' comment), so it reaches line_parse_cmd() - line_trim()
     * must collapse it to an empty szArgBuf so it is dispatched as
     * CMD_NONE: no "unknown command" warning, no state change. This also
     * exercises line_dispatch()'s own CMD_NONE branch ([LINE]133) - the
     * silent no-op is only correct if both the parser (line_trim) and the
     * dispatcher agree on what "blank" means. */
    UC_INFO("(INT-CON-022) Dispatching a script line made only of spaces "
            "and tabs");
    ptLineCtx->bColors = ST_TRUE;
    ptLineCtx->bQuiet  = ST_TRUE;
    uc05_dispatch(ptLineCtx, "   \t  ");
    UC_TEST("[N] (TC-CON-053) whitespace-only line logs no 'unknown "
            "command' warning",
            !uc05_check_last_log_entry("[ERR ]", "Unknown command"));
    UC_TEST("[N] (TC-CON-054) whitespace-only line leaves state untouched",
            ptLineCtx->bColors == ST_TRUE);
    ptLineCtx->bQuiet = ST_FALSE;

    /* -- [LINE]101. Escaped space/tab/paren: copy the char literally -- */
    /* INTENT[INT-CON-023 -> TC-CON-055...057 -> REQ-CON-020 -> UFR-CON-047]:
     * BUG-03 regression, driven end-to-end through 'dir --select' (the
     * only remaining console command that surfaces a raw argv[] token
     * back to the caller, now that TAB completion is unreachable from
     * this binary - see the rationale section below for [LINE]36-44):
     * a backslash-escaped space in a path argument is unescaped to a
     * literal space by line_next_token_unescape(), not treated as two
     * arguments or left with a stray backslash. */
    UC_INFO("(INT-CON-023) 'dir --select' with a backslash-escaped space "
            "in the path (BUG-03)");
    UC_SCRIPT_CREATE(szBuf, sizeof(szBuf),
                      UC05_DIR "/my file.txt", pF);
    UC_SCRIPT_ADD_LINE(pF, "parsing fixture\n");
    UC_SCRIPT_CLOSE(pF);

    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "dir --select " UC05_DIR "/my\\ file.txt");
    UC_TEST("[N] (TC-CON-055) escaped path resolves and is logged "
            "unescaped",
            uc05_check_last_log_entry(
                "[INF ]", "Selected: " UC05_DIR "/my file.txt"));
    ptLineCtx->bQuiet = ST_FALSE;

    UC_CHECK("(TC-CON-056) [Chk] get_selected after 'dir --select'",
             line_get_selected(szBuf, sizeof(szBuf)));
    UC_TEST("[N] (TC-CON-057) selected path has the literal space, no "
            "backslash",
            strcmp(szBuf, UC05_DIR "/my file.txt") == 0);
    line_set_selected(NULL);

    /* -- [LINE]105. Reset the output struct and default to CMD_UNKNOWN -- */
    /* -- [LINE]110. Match argv[0] against the full/short command table -- */
    /* -- [LINE]111. No match: leave eCmd as CMD_UNKNOWN -- */
    /* -- [LINE]134. CMD_UNKNOWN: warn and log, do not treat as fatal -- */
    /* INTENT[INT-CON-024 -> TC-CON-058 -> REQ-CON-020 -> UFR-CON-047]:
     * a command name that matches no entry (full or short) in
     * g_line_aCmds[] dispatches as CMD_UNKNOWN: line_dispatch() logs and
     * warns "Unknown command '<name>'" instead of crashing or silently
     * doing nothing. */
    UC_INFO("(INT-CON-024) Dispatching an unrecognized command name");
    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "zzzznotacommand arg1");
    UC_TEST("[N] (TC-CON-058) unknown command name is reported, not "
            "silently dropped",
            uc05_check_last_log_entry(
                "[ERR ]", "Unknown command 'zzzznotacommand'"));
    ptLineCtx->bQuiet = ST_FALSE;

    /* -- [LINE]110. Match argv[0] against the full/short command table -- */
    /* INTENT[INT-CON-025 -> TC-CON-059 -> REQ-CON-020 -> UFR-CON-047]:
     * the short name ('c') resolves to the same command as the full name
     * ('colors') - line_parse_cmd()'s match loop checks szShort, not
     * only szFull. */
    UC_INFO("(INT-CON-025) Dispatching the short command name 'c' "
            "(colors)");
    ptLineCtx->bColors = ST_TRUE;
    uc05_dispatch(ptLineCtx, "c off");
    UC_TEST("[N] (TC-CON-059) short name 'c' resolves to the 'colors' "
            "command",
            ptLineCtx->bColors == ST_FALSE);
}

/*
 * uc05_test_commands() - Group E: line_cmd_help()/line_cmd_quit()/
 * line_cmd_where()/line_cmd_info() - the four simplest command handlers,
 * driven via R26 grey-box dispatch (uc05_dispatch()). 'colors' and
 * 'history' (also part of Group E in the campaign table) already have
 * their own dedicated coverage in Groups A/C and are not repeated here.
 *
 * NOTE: 'quit' sets bRunning to ST_FALSE as its whole purpose - each
 * 'quit' scenario restores bRunning to ST_TRUE immediately afterward
 * (R24/R25: a forced field is always restored before the next test
 * group runs), since line_exec_script() itself refuses to run at all
 * once bRunning is FALSE ([LINE]56).
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]114. Extra arguments are warned about, not fatal --
 *   -- [LINE]115. Print the banner and one row per registered command --
 *   -- [LINE]118. Extra arguments are warned about, not fatal --
 *   -- [LINE]119. Print farewell and request the console loop to stop --
 *   -- [LINE]122. Extra arguments are warned about, not fatal --
 *   -- [LINE]123. Print the working directory --
 *   -- [LINE]124. Print the selected path, or '(none)' if empty --
 *   -- [LINE]127. Extra arguments are warned about, not fatal --
 *   -- [LINE]128. Print the selected path, or '(none)' if empty --
 *   -- [LINE]129. Print trace/colors/history status lines --
 *   -- [LINE]130. Print the loaded-binary status line --
 *   -- [LINE]136. Look up the handler for this command id --
 *   -- [LINE]138. Call the handler and propagate/report its result --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc05_test_commands(void)
{
    line_context_t *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;

    printf("\n--- Group E: help / quit / where / info ---\n");

    /* -- [LINE]115. Print the banner and one row per registered command -- */
    /* -- [LINE]136. Look up the handler for this command id -- */
    /* -- [LINE]138. Call the handler and propagate/report its result -- */
    /* INTENT[INT-CON-026 -> TC-CON-060...061 -> REQ-CON-020 -> UFR-CON-005]:
     * 'help' always logs "help displayed" once the command table has been
     * printed; extra arguments are warned about but the table still
     * prints (does not block on the warning). Every successful dispatch
     * in this file exercises line_dispatch()'s handler lookup and
     * call/propagate step the same way - 'help' is simply the first one
     * in this test function to serve as the citation. */
    UC_INFO("(INT-CON-026) Dispatching 'help' and 'help extra'");
    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "help");
    UC_TEST("[N] (TC-CON-060) 'help' logs 'help displayed'",
            uc05_check_last_log_entry("[INF ]", "help displayed"));

    /* -- [LINE]114. Extra arguments are warned about, not fatal -- */
    uc05_dispatch(ptLineCtx, "help extra");
    UC_TEST("[N] (TC-CON-061) 'help extra' logs an extra-argument warning",
            uc05_check_last_log_entry(
                "[ERR ]", "help: ignoring extra arguments"));
    ptLineCtx->bQuiet = ST_FALSE;

    /* -- [LINE]119. Print farewell and request the console loop to stop -- */
    /* INTENT[INT-CON-027 -> TC-CON-062...063 -> REQ-CON-020 -> UFR-CON-006]:
     * 'quit' logs "quit requested" and sets bRunning to ST_FALSE; an
     * extra argument is warned about but does not block the shutdown
     * request from taking effect (unlike a NULL/not-initialized guard,
     * this warning path falls through to the action). bRunning is
     * restored to ST_TRUE immediately after each check. */
    UC_INFO("(INT-CON-027) Dispatching 'quit' and 'quit extra'");
    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "quit");
    UC_TEST("[N] (TC-CON-062) 'quit' logs 'quit requested' and stops "
            "the console loop",
            uc05_check_last_log_entry("[INF ]", "quit requested")
            && ptLineCtx->bRunning == ST_FALSE);
    ptLineCtx->bRunning = ST_TRUE;

    /* -- [LINE]118. Extra arguments are warned about, not fatal -- */
    uc05_dispatch(ptLineCtx, "quit extra");
    UC_TEST("[N] (TC-CON-063) 'quit extra' warns but still stops the "
            "console loop",
            uc05_check_last_log_entry(
                "[ERR ]", "quit: ignoring extra arguments")
            && ptLineCtx->bRunning == ST_FALSE);
    ptLineCtx->bRunning = ST_TRUE;
    ptLineCtx->bQuiet   = ST_FALSE;

    /* -- [LINE]123. Print the working directory -- */
    /* -- [LINE]124. Print the selected path, or '(none)' if empty -- */
    /* INTENT[INT-CON-028 -> TC-CON-064...066 -> REQ-CON-020 -> UFR-CON-007]:
     * 'where' logs both the cwd and the current selection - an empty
     * selection logs sel='', a set selection logs the exact path;
     * extra arguments are warned about but do not block the output. */
    UC_INFO("(INT-CON-028) Dispatching 'where' with no selection, then "
            "with a selection set, then with an extra argument");
    line_set_selected(NULL);
    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "where");
    UC_TEST("[N] (TC-CON-064) 'where' with no selection logs sel=''",
            uc05_check_last_log_entry("[INF ]", "sel=''"));

    line_set_selected(UC05_DIR "/my file.txt");
    uc05_dispatch(ptLineCtx, "where");
    UC_TEST("[N] (TC-CON-065) 'where' with a selection logs the exact "
            "path",
            uc05_check_last_log_entry(
                "[INF ]", "sel='" UC05_DIR "/my file.txt'"));
    line_set_selected(NULL);

    /* -- [LINE]122. Extra arguments are warned about, not fatal -- */
    uc05_dispatch(ptLineCtx, "where extra");
    UC_TEST("[N] (TC-CON-066) 'where extra' warns but still logs the "
            "status",
            uc05_check_last_log_entry(
                "[ERR ]", "where: ignoring extra arguments"));
    ptLineCtx->bQuiet = ST_FALSE;

    /* -- [LINE]128. Print the selected path, or '(none)' if empty -- */
    /* -- [LINE]129. Print trace/colors/history status lines -- */
    /* -- [LINE]130. Print the loaded-binary status line -- */
    /* -- [LINE]127. Extra arguments are warned about, not fatal -- */
    /* INTENT[INT-CON-029 -> TC-CON-067...068 -> REQ-CON-020 -> UFR-CON-008]:
     * 'info' always logs "info: displayed dashboard" once every status
     * line (selection/trace/colors/history/binary) has been printed;
     * extra arguments are warned about but do not block the dashboard. */
    UC_INFO("(INT-CON-029) Dispatching 'info' and 'info extra'");
    ptLineCtx->bQuiet = ST_TRUE;
    uc05_dispatch(ptLineCtx, "info");
    UC_TEST("[N] (TC-CON-067) 'info' logs 'info: displayed dashboard'",
            uc05_check_last_log_entry(
                "[INF ]", "info: displayed dashboard"));

    uc05_dispatch(ptLineCtx, "info extra");
    UC_TEST("[N] (TC-CON-068) 'info extra' logs an extra-argument warning",
            uc05_check_last_log_entry(
                "[ERR ]", "info: ignoring extra arguments"));
    ptLineCtx->bQuiet = ST_FALSE;
}

/*
 * uc05_test_script() - Group G: line_exec_script()/line_exec_script_line()
 * (full-run and debug-step modes) and line_cmd_script() (the "script
 * <file>" console command, P51 - a nested script invoked from within
 * an already-running outer script).
 *
 * This is the exact mechanism R26 (CLAUDE.md) relies on to drive every
 * console-dispatch test in use_case_02.c/use_case_04.c
 * (line_enable_script_debug() + line_run() one line at a time) - this
 * group verifies the mechanism itself, not just uses it.
 *
 * Code Coverage:
 *   line.c:
 *   -- [LINE]52. Strip trailing CR/LF --
 *   -- [LINE]53. Skip comment lines and blank lines --
 *   -- [LINE]54. Parse then dispatch; a parse failure is reported as ST_ERROR --
 *   -- [LINE]57. Open the script file on first call; fopen failure -> ST_ERROR --
 *   -- [LINE]58. Full-run mode: dispatch every line until EOF or quit --
 *   -- [LINE]59. Debug-step mode: dispatch exactly one line per call --
 *   -- [LINE]60. EOF in debug-step mode: close, reset, auto-disable bDebugSteps --
 *   -- [LINE]63. Missing filename argument: warn, do not abort the caller --
 *   -- [LINE]64. Run the nested script; a failure is reported, never propagated --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc05_test_script(void)
{
    line_context_t *ptLineCtx = (line_context_t *)ptCtx->ptConsoleCtx;
    char             szOuter[ST_MAX_PATH];
    char             szInner[ST_MAX_PATH];
    FILE            *pF;

    printf("\n--- Group G: line_exec_script / line_cmd_script ---\n");

    /* -- [LINE]52. Strip trailing CR/LF -- */
    /* -- [LINE]53. Skip comment lines and blank lines -- */
    /* -- [LINE]54. Parse then dispatch; a parse failure is reported as ST_ERROR -- */
    /* -- [LINE]58. Full-run mode: dispatch every line until EOF or quit -- */
    /* INTENT[INT-CON-013 -> TC-CON-033...035 -> REQ-CON-022 -> UFR-CON-048]:
     * in full-run mode, line_exec_script() dispatches every real command
     * line to completion, silently skipping comment ('#') and blank
     * lines - the last real command decides the observable end state. */
    UC_INFO("(INT-CON-013) Full-run mode: comment/blank lines + two "
            "real commands");
    UC_SCRIPT_CREATE(szOuter, sizeof(szOuter),
                      UC05_DIR "/script_full.txt", pF);
    UC_SCRIPT_ADD_LINE(pF, "# comment line\n");
    UC_SCRIPT_ADD_LINE(pF, "\n");
    UC_SCRIPT_ADD_LINE(pF, "colors off\n");
    UC_SCRIPT_ADD_LINE(pF, "colors on\n");
    UC_SCRIPT_CLOSE(pF);

    strncpy(ptLineCtx->szScriptFile, szOuter, ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';
    UC_CHECK("(TC-CON-033) [Chk] line_run() full-run mode", line_run());
    UC_TEST("[N] (TC-CON-034) comment/blank lines skipped, "
            "both real commands ran",
            ptLineCtx->bColors == ST_TRUE);
    ptLineCtx->szScriptFile[0] = '\0';
    UC_TEST("[N] (TC-CON-035) still running (no 'quit' in the script)",
            ptLineCtx->bRunning == ST_TRUE);

    /* -- [LINE]59. Debug-step mode: dispatch exactly one line per call -- */
    /* -- [LINE]60. EOF in debug-step mode: close, reset, auto-disable bDebugSteps -- */
    /* INTENT[INT-CON-014 -> TC-CON-036...041 -> REQ-CON-022 -> UFR-CON-048]:
     * with bDebugSteps enabled, each line_run() call dispatches exactly
     * one script line; the call after the last line closes the file
     * and automatically resets bDebugSteps to FALSE (R26 contract -
     * every R26 console-dispatch test in use_case_02.c/use_case_04.c
     * relies on this exact behaviour). */
    UC_INFO("(INT-CON-014) Debug-step mode: one line per call, "
            "auto-disable at EOF");
    UC_SCRIPT_CREATE(szOuter, sizeof(szOuter),
                      UC05_DIR "/script_debug.txt", pF);
    UC_SCRIPT_ADD_LINE(pF, "colors off\n");
    UC_SCRIPT_ADD_LINE(pF, "colors on\n");
    UC_SCRIPT_CLOSE(pF);

    strncpy(ptLineCtx->szScriptFile, szOuter, ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';
    line_enable_script_debug();

    UC_CHECK("(TC-CON-036) [Chk] line_run() debug-step call 1/3", line_run());
    UC_TEST("[N] (TC-CON-037) first line dispatched ('colors off')",
            ptLineCtx->bColors == ST_FALSE);
    UC_CHECK("(TC-CON-038) [Chk] line_run() debug-step call 2/3", line_run());
    UC_TEST("[N] (TC-CON-039) second line dispatched ('colors on')",
            ptLineCtx->bColors == ST_TRUE);
    UC_CHECK("(TC-CON-040) [Chk] line_run() debug-step call 3/3 (EOF)",
             line_run());
    UC_TEST("[N] (TC-CON-041) bDebugSteps auto-disabled at EOF",
            ptLineCtx->bDebugSteps == ST_FALSE);
    ptLineCtx->szScriptFile[0] = '\0';

    /* -- [LINE]63. Missing filename argument: warn, do not abort the caller -- */
    /* -- [LINE]64. Run the nested script; a failure is reported, never propagated -- */
    /* INTENT[INT-CON-015 -> TC-CON-042...043 -> REQ-CON-022 -> UFR-CON-048]:
     * line_cmd_script() (P51, the 'script <file>' console command) runs
     * a nested script from within an already-running outer script; a
     * missing filename argument or a nested script that fails to open
     * are both reported but never abort the outer script. */
    UC_INFO("(INT-CON-015) Nested 'script <file>' from within a running "
            "outer script");
    UC_SCRIPT_CREATE(szInner, sizeof(szInner),
                      UC05_DIR "/script_inner.txt", pF);
    UC_SCRIPT_ADD_LINE(pF, "colors off\n");
    UC_SCRIPT_CLOSE(pF);

    UC_SCRIPT_CREATE(szOuter, sizeof(szOuter),
                      UC05_DIR "/script_outer.txt", pF);
    if (pF != NULL)
    {
        fprintf(pF, "script %s\n", szInner);
    }
    UC_SCRIPT_ADD_LINE(pF, "script\n");
    UC_SCRIPT_ADD_LINE(pF, "script /no/such/file_xyz.txt\n");
    UC_SCRIPT_ADD_LINE(pF, "colors on\n");
    UC_SCRIPT_CLOSE(pF);

    strncpy(ptLineCtx->szScriptFile, szOuter, ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';
    UC_CHECK("(TC-CON-042) [Chk] line_run() outer script with nested "
             "'script' calls",
             line_run());
    UC_TEST("[N] (TC-CON-043) outer script ran to completion past both "
            "the missing-arg and the failing nested script",
            ptLineCtx->bColors == ST_TRUE);
    ptLineCtx->szScriptFile[0] = '\0';

    /* -- [LINE]57. Open the script file on first call; fopen failure -> ST_ERROR -- */
    /* INTENT[INT-CON-016 -> TC-CON-044 -> REQ-CON-022 -> UFR-CON-048]:
     * a top-level --script run (bypassing line_cmd_script) against a
     * non-existent file surfaces ST_ERROR directly from line_run(). */
    UC_INFO("(INT-CON-016) Top-level --script run against a missing "
            "file");
    strncpy(ptLineCtx->szScriptFile, UC05_DIR "/no_such_script.txt",
            ST_MAX_PATH - 1);
    ptLineCtx->szScriptFile[ST_MAX_PATH - 1] = '\0';
    UC_TEST("[R] (TC-CON-044) line_run() with a missing script -> ST_ERROR",
            line_run() == ST_ERROR);
    ptLineCtx->szScriptFile[0] = '\0';
}

/*
 * uc05_test_console_raw_input() - console.c raw-input layer
 * (win_console.c on this platform): console_set_raw()/console_restore()/
 * console_read_key() + CON_KEY_* constant sanity (console.h). Not
 * line.c - a separate module - but ported here (from the retired
 * use_case_04_2.c) so that file can be deleted outright, per Tonton
 * Marcel's 2026-07-25 direction to finish retiring use_case_04_2.c/
 * use_case_04_3.c before starting never-tested line.c functions.
 *
 * console_set_raw()'s pipe-vs-real-console success branches are
 * inherently environment-dependent (mintty pipe vs cmd.exe console vs
 * headless/CI non-TTY) - whichever branch this run actually takes,
 * the intent and the tag stay documented here (R14 intent-stable).
 *
 * Code Coverage:
 *   win_console.c:
 *   -- [WIN_CONSOLE]5. Idempotent: already active -> ST_NO_ERROR --
 *   -- [WIN_CONSOLE]6. FILE_TYPE_UNKNOWN / FILE_TYPE_DISK - not a TTY --
 *   -- [WIN_CONSOLE]7. Restore console mode if it was a real console; always reset state --
 *   -- [WIN_CONSOLE]8. Reject a NULL output pointer --
 *   -- [WIN_CONSOLE]9. No raw mode active -> ST_ERROR, *piKey=CON_KEY_EOF --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc05_test_console_raw_input(void)
{
    st_error_t eSet;
    int        iKey;

    printf("\n--- Group CON-1: console.c raw-input layer ---\n");

    /* -- [WIN_CONSOLE]8. Reject a NULL output pointer -- */
    /* -- [WIN_CONSOLE]9. No raw mode active -> ST_ERROR, *piKey=CON_KEY_EOF -- */
    /* INTENT[INT-CON-017 -> TC-CON-045...046 -> REQ-CON-017 -> UFR-CON-007]:
     * console_read_key(NULL) rejects a NULL output pointer; with no
     * raw mode active it also refuses to read. */
    UC_INFO("(INT-CON-017) console_read_key() guard/no-raw-mode checks");
    UC_TEST("[R] (TC-CON-045) console_read_key(NULL) -> ST_ERROR",
            console_read_key(NULL) == ST_ERROR);
    UC_TEST("[R] (TC-CON-046) console_read_key() with no raw mode active "
            "-> ST_ERROR",
            console_read_key(&iKey) == ST_ERROR);

    /* -- [WIN_CONSOLE]7. Restore console mode if it was a real console; always reset state -- */
    /* INTENT[INT-CON-018 -> TC-CON-047...048 -> REQ-CON-017 -> UFR-CON-007]:
     * console_restore() is idempotent: safe to call with no prior
     * console_set_raw(), and safe to call twice in a row. */
    UC_INFO("(INT-CON-018) console_restore() idempotency");
    UC_TEST("[N] (TC-CON-047) console_restore() without set_raw -> "
            "ST_NO_ERROR",
            console_restore() == ST_NO_ERROR);
    UC_TEST("[N] (TC-CON-048) console_restore() second call -> ST_NO_ERROR",
            console_restore() == ST_NO_ERROR);

    /* -- [WIN_CONSOLE]5. Idempotent: already active -> ST_NO_ERROR -- */
    /* -- [WIN_CONSOLE]6. FILE_TYPE_UNKNOWN / FILE_TYPE_DISK - not a TTY -- */
    /* INTENT[INT-CON-019 -> TC-CON-049...050 -> REQ-CON-017 -> UFR-CON-007]:
     * console_set_raw() succeeds and is idempotent when stdin is a real
     * TTY/pipe (interactive run); under `make tests` stdin is normally
     * not a TTY, so it returns ST_ERROR instead - either way, the
     * outcome is reported, not asserted as a hard pass/fail. */
    UC_INFO("(INT-CON-019) console_set_raw() idempotency (environment-"
            "dependent outcome)");
    eSet = console_set_raw();
    if (eSet == ST_NO_ERROR)
    {
        UC_TEST("[N] (TC-CON-049) console_set_raw() second call is "
                "idempotent",
                console_set_raw() == ST_NO_ERROR);
        console_restore();
        printf("  [INFO] console_set_raw() succeeded (interactive TTY)\n");
    }
    else
    {
        printf("  [INFO] (TC-CON-050) console_set_raw() returned ST_ERROR "
               "(stdin not a TTY - expected under make tests / CI)\n");
    }

    /* INTENT[INT-CON-020 -> TC-CON-051 -> REQ-CON-017 -> UFR-CON-007]:
     * CON_KEY_* constants (console.h) fall in their documented ranges
     * so line_read_rich()'s switch logic stays unambiguous: control
     * codes in 0x01..0x1F, extended keys >= 0x200. */
    UC_INFO("(INT-CON-020) CON_KEY_* constant range sanity");
    UC_TEST("[N] (TC-CON-051) CON_KEY_* constants in their documented "
            "ranges",
            CON_KEY_CTRL_C >= 0x01 && CON_KEY_CTRL_C <= 0x1F
            && CON_KEY_ENTER >= 0x01 && CON_KEY_ENTER <= 0x1F
            && CON_KEY_ESC == 0x1B
            && CON_KEY_BACKSPACE == 0x7F
            && CON_KEY_UP >= 0x200 && CON_KEY_DOWN >= 0x200
            && CON_KEY_LEFT >= 0x200 && CON_KEY_RIGHT >= 0x200
            && CON_KEY_HOME >= 0x200 && CON_KEY_END >= 0x200
            && CON_KEY_DELETE >= 0x200);

    TEST_MANUAL(
        "[S] Typing characters",
        "Type 'hello' then ENTER. Did 'hello' appear character "
        "by character at the prompt?");
    TEST_MANUAL(
        "[S] Cursor left/right",
        "Type 'abc', press LEFT twice, type 'X'. "
        "Is the result 'aXbc'?");
    TEST_MANUAL(
        "[S] Home / End",
        "Type 'abc', press Home, type 'Z'. "
        "Is the result 'Zabc'? Now press End, type '!'. "
        "Is the result 'Zabc!'?");
    TEST_MANUAL(
        "[S] Backspace",
        "Type 'hello', press Backspace twice. "
        "Is the result 'hel'?");
    TEST_MANUAL(
        "[S] Delete",
        "Type 'hello', press Home, press Delete twice. "
        "Is the result 'llo'?");
    TEST_MANUAL(
        "[S] ESC clears line",
        "Type 'hello', press ESC. "
        "Is the line cleared (prompt only, empty input)?");
    TEST_MANUAL(
        "[S] CTRL+Q quits",
        "Press CTRL+Q. Did 'quit' appear at the prompt and "
        "the application exit cleanly?");
    TEST_MANUAL(
        "[S] CTRL+T opens trace",
        "Press CTRL+T. Did 'trace' appear at the prompt and "
        "the trace toggle execute?");
    TEST_MANUAL(
        "[S] UP/DOWN history navigation",
        "Type a command, press ENTER, then UP: does it reappear?");
    TEST_MANUAL(
        "[S] TAB completes 'he' to 'help'",
        "Type 'he' and press TAB: does it complete to 'help'?");
    TEST_MANUAL(
        "[S] TAB ghost text for multiple matches",
        "Type 'e' and press TAB twice: does ghost cycle 'dit'/'xecute'?");
    TEST_MANUAL(
        "[S] TAB path completion for 'src/'",
        "Type 'dir src/' and press TAB: does it list src/ entries?");
    TEST_MANUAL(
        "[S] Contextual prompt with [T] when trace is open",
        "Run 'trace on': does the prompt show [T]?");
    TEST_MANUAL(
        "[S] Contextual prompt with [file] after dir selection",
        "Open dir, press SPACE on a file: does prompt show [file]?");
    TEST_MANUAL(
        "[S] colors off removes ANSI from output",
        "Run 'colors off': is the warning text uncoloured?");
}

/*
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 *
 * [LINE]94 (line_trim: NULL guard) and [LINE]104 (line_parse_cmd: NULL
 * input/output guard) are unreachable from this test binary: line_trim()
 * has exactly one call site, line_parse_cmd(), which only ever passes
 * `ptParsed->szArgBuf` - a local array field of a stack-allocated
 * `parsed_cmd_t`, never NULL. line_parse_cmd() itself has exactly two
 * call sites, line_exec_script_line() and line_run(), both always
 * passing a non-NULL local `szInput` stack buffer and `&tParsed`.
 *
 * [LINE]109 (line_parse_cmd: "no token produced" branch) is unreachable
 * by construction, not merely untested: line_trim() ([LINE]96/97)
 * guarantees `ptParsed->szArgBuf` is either fully empty (caught earlier
 * by [LINE]107, before the tokenizer ever runs) or starts with a
 * non-whitespace character. In the latter case
 * line_next_token_unescape() ([LINE]99) always finds and returns at
 * least one token on its first call, so `iArgIdx` can never be 0 once
 * [LINE]107 has been passed.
 *
 * [LINE]55, [LINE]56 (line_exec_script: NULL/empty path, not-initialized)
 * and [LINE]61, [LINE]62 (line_cmd_script: NULL ptParsed, not-initialized) are
 * defensive guards unreachable through either public call path in this
 * binary:
 *   - line_exec_script() is only ever called from line_run() (guarded by
 *     `if (szScriptFile[0] != '\0')`, so never with an empty path, and
 *     always with the local `g_line_ptCtx.szScriptFile` array, never
 *     NULL) or from line_cmd_script() (szPath is a local stack buffer,
 *     never NULL; empty would require a parser producing an empty
 *     argv[1] token, which line_parse_cmd()'s whitespace-split cannot
 *     produce for an `iArgc >= 2` command).
 *   - Both line_exec_script() and line_cmd_script() re-check
 *     `g_line_ptCtx.bRunning`, but line_dispatch() (their only route to
 *     being called with a non-default ptParsed) and line_run() (the only
 *     route to line_exec_script() with `bDebugSteps` state) already
 *     return ST_ERROR on `!bRunning` before ever reaching either
 *     function - the same class of already-covered-upstream guard as
 *     [DIR]46/47 in dir.c (see use_case_04.c's own rationale section).
 *   - line_cmd_script()'s `ptParsed == NULL` guard is unreachable because
 *     line_dispatch() always calls handlers with `&tParsed`, a non-NULL
 *     local of line_run()/line_exec_script_line().
 *
 * [LINE]25, [LINE]26, [LINE]27, [LINE]28 (line_history_add: NULL/empty/
 * duplicate guards and the store+wrap logic itself) and [LINE]29,
 * [LINE]30 (line_history_get: NULL buffer / out-of-range guards) are
 * genuinely unreachable from this test binary (2026-07-25 API-visibility
 * pass, CLAUDE.md P72): line_history_add() and line_history_get() are
 * `static` in line.c with exactly two call sites each -
 *   - line_history_add(): line_read_rich() on ENTER (interactive raw-
 *     terminal loop, never dispatched from a script) and
 *     line_history_load() (always passing a line already checked
 *     non-empty and non-comment - see [LINE]34).
 *   - line_history_get(): line_cmd_history() ([LINE]76, R26-dispatchable
 *     "history"/"history N" - see uc05_test_history(), which exercises
 *     the success-path virtual->physical mapping indirectly, hence
 *     [LINE]31 is NOT listed here) always with a valid local buffer and
 *     a virtual index in [iStart, iCount); line_read_rich() (UP/DOWN
 *     navigation, interactive only).
 * Closing this gap black-box would need synthetic keystroke injection
 * into line_read_rich() (P72, deferred, not implemented).
 * uc05_history_seed() seeds ring state for [LINE]76's dispatch tests via
 * direct field writes, NOT by calling line_history_add() - it is test
 * fixture setup, not a verification of line_history_add() itself.
 *
 * [LINE]33 (line_history_save: write to file), [LINE]34 (line_history_load:
 * read lines, skip blank/comment) and [LINE]35 (line_history_load: missing
 * file is not an error) are only reachable with the default path (`NULL`,
 * resolved from `$HOME`/`$USERPROFILE`) from line_init()/line_shutdown() -
 * see [[test-tagging-campaign]] memory for the $HOME-redirection technique
 * considered and deferred (risk of touching the real developer's
 * `~/.st4ever_history` if done carelessly).
 *
 * [LINE]36, [LINE]37, [LINE]38, [LINE]39, [LINE]40, [LINE]41, [LINE]42,
 * [LINE]43, [LINE]44 (line_complete_cmd_query()/line_complete_path_query()
 * and their line_split_path()/line_unescape_path()/line_escape_path()
 * helpers, including the BUG-03 space-in-filename regression previously
 * covered by a dedicated automated test) are entirely unreachable: both
 * query functions are `static` with their only call site being
 * line_read_rich() on TAB (interactive only) - no console command
 * dispatches path/command completion. Same P72 gap as line_history_add()/
 * get() above; the BUG-03 regression is only re-verifiable manually
 * (`make manual UC=05`, "TAB path completion for 'src/'" below) until
 * P72 closes this gap.
 *
 * [LINE]65, [LINE]66 (line_cmd_colors: NULL ptParsed, not-initialized),
 * [LINE]72, [LINE]73 (line_cmd_history: NULL ptParsed, not-initialized),
 * [LINE]112, [LINE]113 (line_cmd_help), [LINE]116, [LINE]117
 * (line_cmd_quit), [LINE]120, [LINE]121 (line_cmd_where) and [LINE]125,
 * [LINE]126 (line_cmd_info) all follow the same already-covered-upstream
 * reasoning as [LINE]61/62 above - line_dispatch() always calls handlers
 * with a non-NULL local `parsed_cmd_t` and already gates `!bRunning`
 * before any handler runs.
 *
 * [LINE]131, [LINE]132 (line_dispatch: NULL ptParsed, not-initialized) are
 * unreachable for the same reason one level up: line_dispatch() has
 * exactly two call sites, line_exec_script_line() and line_run(), both
 * always passing a non-NULL local `parsed_cmd_t` (`&tParsed`) and both
 * only reachable while `bRunning` is already `ST_TRUE` (either as their
 * own loop condition, or - for a single interactive line - the state the
 * whole read/dispatch cycle started in).
 *
 * [LINE]135 (line_dispatch: command id outside g_line_aHandlers[] bounds)
 * and [LINE]137 (line_dispatch: NULL handler slot) are unreachable by
 * construction, not merely untested: by the time either check runs,
 * `eCmd` has already been excluded from being CMD_NONE ([LINE]133) or
 * CMD_UNKNOWN ([LINE]134) by the two branches immediately above it - the
 * only other values `line_parse_cmd()` ([LINE]110) ever assigns to
 * `ptParsed->eCmd` are `ptEntry->eId` from `g_line_aCmds[]`, a table
 * hand-built with valid `CMD_*` values in `[1, CMD_COUNT-1]`. Every one
 * of those indices has a non-NULL entry in `g_line_aHandlers[]` (only
 * index 0, CMD_NONE, is NULL, and CMD_NONE never reaches this far) - so
 * neither guard can be hit through the real parsing path, the same class
 * of unreachable-by-construction guard as [LINE]109 above.
 *
 * [LINE]139, [LINE]140, [LINE]141, [LINE]142, [LINE]143, [LINE]144
 * (line_build_prompt()), [LINE]145, [LINE]146, [LINE]147, [LINE]148
 * (line_redraw()) and [LINE]149, [LINE]150 (line_shortcut() - the
 * prompt-rendering helpers) are entirely unreachable, the same P72
 * gap as [LINE]36, [LINE]37, [LINE]38, [LINE]39, [LINE]40, [LINE]41,
 * [LINE]42, [LINE]43, [LINE]44 above: all three are `static` with every
 * call site
 * (each other, plus line_read_rich() itself) inside the interactive raw-
 * terminal loop - no console command or script line ever reaches them.
 * Unlike line_complete_cmd_query()/path_query() (pure computation, no
 * visible side effect beyond a return value), these three also `printf()`
 * directly to the real terminal (cursor movement escapes, prompt/ghost
 * text redraw) - even a hypothetical future P72 keystroke-injection
 * harness would still need to capture stdout to assert anything beyond
 * "did not crash", not just synthesize input. Only re-verifiable manually
 * (`make manual UC=05`, most of the TEST_MANUAL block below exercises
 * this indirectly - prompt content, ghost text, redraw-on-resize).
 */

int main(void)
{
    char *args[] = {"UC05"};

    printf("\n");
    printf("================================================================\n");
    printf(" UC5 - line.c campaign Groups A/C/D/E/G + console.c CON-1:\n");
    printf("       history dispatch, colors, selected, parsing, "
           "help/quit/where/info, script, raw input\n");
    printf("================================================================\n");

    uc05_make_testdata();

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC5) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc05_test_history();
        uc05_test_colors_and_selected();
        uc05_test_parsing();
        uc05_test_commands();
        uc05_test_script();
        uc05_test_console_raw_input();
    }
    else
    {
        printf("  [SKIP] (UC5) ST_MAIN_CTX Object Check failed\n\n");
    }

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" All tests PASSED.\n");
    }
    else
    {
        printf(" %d test(s) FAILED.\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
