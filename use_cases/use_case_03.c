/*
 * use_case_03.c - UC3 Validation: GUI & Direct2D renderer (renderer.c
 *                   portable layer + win_D2D.c backend)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-xxx-NNN → TC-xxx-NNN → REQ-xxx-NNN -> UFR-xxx-NNN]
 *
 * Strategy (R23/R24/R25/R26,  model: use_case_00.c/01.c/02.c):
 *   ptCtx is captured once in main() via ST4Ever_init() (R24 §"Accès aux
 *   contextes de modules"); gui_init() is already done by ST4Ever_init(),
 *   so groups reuse it directly - no local gui_init()/trace_init().
 *
 * This use_case_03.c makes use of the "D2D Spy" feature that records, on
 * request, the internal parameters sent to the platform-specific rendering
 * functions (e.g. D2D on Windows). The spied values are available through
 * the gui_context_t* ptCtx->aptWnd[idx]->ptRenderer->pPlatform pointer.
 * 
 * Introduction of a specific helper to look for the last LOG_xxx message
 * (see uc03_check_last_log_entry()) : this helper could be useful for other
 * use_cases_*.c - TODO: there may be a need to create a use_cases.c top-level
 * file for common testing functions
 *
 * TEST MATRIX - UC3:
 *   [N] Nominal    : 138 tests - Spied D2D functions, widget creation/
 *                                tree/layout/clipping/hit-test, widget
 *                                scenes drawn in a real window
 *   [R] Robustness :  84 tests - NULL/invalid parameters on every public
 *                                renderer_*() and widget_*() function,
 *                                UTF-8 truncation, tree cycles, text
 *                                measure failures
 *   [S] Skipped    :   0 tests - manual tests are replaced by D2D spies
 *
 * Test groups:
 *   Group 1: renderer lifecycle guards - create/destroy/resize/
 *            get_font_metrics(_f)/measure_text reject NULL params
 *   Group 2: draw primitive guards - begin/end_draw, fill_rect,
 *            draw_rect, draw_line, draw_text reject NULL params
 *   Group 3: real window + draw_text spy (auto) + remaining visual
 *            checks (manual)
 *   Group 4: widgets sandbox without a window (UC34.1) - 4a creation,
 *            4b tree, 4c layout/clipping/hidden/hit-test (fake
 *            renderer, FIXED-size widgets)
 *   Group 5: widgets sandbox in a real window (UC34.1) - scenes built
 *            by the paint callback, checked with D2D spies: FIT label,
 *            FIT row (UTF-8, no overlap), truncation at row/window
 *            edge, hidden child, hit-test, tree release on close
 *
 * Exit code: 0 = all tests passed, 1 = one or more failures.
 */

#include "use_cases.h"
#include <string.h>

#ifdef ST_PLATFORM_WINDOWS
#include "../win/win.h"
#endif

int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;
int       g_log_last_line = 0;

static ST4Ever_context_t *ptCtx;

/* Dummy non-NULL pointer used to test NULL-guard bypasses (never
 * dereferenced by renderer.c - all guarded calls in Group 1/2 return
 * before reaching the platform layer) */
static int g_dummy = 0;

/* Test function to create a test GUI window */
static void uc03_paint_cb(gui_window_t   hWnd,
                            gui_event_t   *ptEvent,
                            void          *pCtx);

/* Helper for log file inspection */
static int uc03_check_last_log_entry(const char *szTag,
                                       const char *szContent)
{
    FILE     *pFile;
    int       iLine = 0;
    char      szLine[TRACE_VIEW_LINE_LEN];
    
    if (szTag == NULL || szContent == NULL)
    {
        return iLine;
    }

    pFile  = fopen(TRACE_LOGFILE, "r");
    if (pFile == NULL)
    {
        return iLine;
    }

    while (fgets(szLine, (int)sizeof(szLine), pFile) != NULL)
    {
        iLine++;
    }

    if (iLine == g_log_last_line) 
    {
        printf("[LOG CHECK] No new message logged since last check...\n");
        return 0;
    }

    g_log_last_line = iLine;
	
    if (strstr(szLine, szTag) == NULL || strstr(szLine, szContent) == NULL)
    {
        printf("[LOG CHECK] No matching pattern in last log message...\n");
        iLine = 0;
    }
    
    fclose(pFile);
    return iLine;
}


/* ------------------------------------------------------------------
 * Group 1: renderer lifecycle guards
 * ------------------------------------------------------------------ */

/*
 * uc03_test_lifecycle_guards() - renderer_create/destroy/resize/
 *                                 get_font_metrics reject NULL params
 *
 * Code Coverage:
 *   renderer.c:
 *   -- [RND]1. renderer_create rejects NULL hWnd or phCtx --
 *   -- [RND]2. renderer_resize rejects NULL hCtx --
 *   -- [RND]3. renderer_get_font_metrics rejects NULL params --
 *   -- [RND]10. renderer_destroy rejects NULL phCtx or *phCtx --
 *   -- [RND]12. renderer_create returns any platform-related error --
 *   -- [RND]22. renderer_get_font_metrics_f rejects NULL params --
 *   -- [RND]24. renderer_measure_text rejects NULL params --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc03_test_lifecycle_guards(void)
{
    renderer_t hR;
    st_error_t eRet;
    int        iW;
    int        iH;

    printf("\n--- Test group 1: renderer lifecycle guards ---\n");

    /* -- [RND]1. renderer_create rejects NULL hWnd or phCtx -- */
    /* -- [RND]12. renderer_create returns any platform-related error -- */
	/* INTENT[INT-RND-001 → TC-RND-001...004 → REQ-RND-001 → UFR-xxx-yyy]:
     * renderer_create() with NULL or incorrect inputs must return ST_ERROR 
	 * and leave the output handle untouched (still NULL) */
	hR   = NULL;
    UC_INFO("(INT-RND-001) Checking NULL parameter on renderer_create()");
    
	eRet = renderer_create((gui_window_t)(void *)&g_dummy, NULL);
	UC_TEST("[R] (TC-RND-001) renderer_create(NULL phCtx) -> ST_ERROR",
            eRet == ST_ERROR);
	UC_TEST("[N] (TC-RND-002) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL parameter"));
    
	eRet = renderer_create(NULL, &hR);
    UC_TEST("[R] (TC-RND-003) renderer_create(NULL hWnd) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-004) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL parameter"));
    
	eRet = renderer_create((gui_window_t)(void *)&g_dummy, &hR);
	UC_TEST("[R] (TC-RND-005) renderer_create() -> ST_ERROR due to platform",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-006) Trace log last [ERR] is from platform",
            uc03_check_last_log_entry("[ERR ]", "renderer_platform_create failed"));
    UC_TEST("[R] (TC-RND-007) renderer_create(NULL hWnd): handle stays NULL",
            hR == NULL);
	
    /* -- [RND]10. renderer_destroy rejects NULL phCtx or *phCtx -- */
    /* INTENT[INT-RND-002 → TC-RND-008...011 → REQ-RND-002 → UFR-xxx-yyy]:
     * renderer_destroy(NULL) and renderer_destroy(&hR) with *hR==NULL
     * must both return ST_ERROR */
    UC_INFO("(INT-RND-002) Checking NULL parameter on renderer_destroy()");
    eRet = renderer_destroy(NULL);
    UC_TEST("[R] (TC-RND-008) renderer_destroy(NULL) -> ST_ERROR",
            eRet == ST_ERROR);
	UC_TEST("[N] (TC-RND-009) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    
    hR   = NULL;
    eRet = renderer_destroy(&hR);
    UC_TEST("[R] (TC-RND-010) renderer_destroy(*phCtx=NULL) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-011) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));

    /* -- [RND]2. renderer_resize rejects NULL hCtx -- */
    /* INTENT[INT-RND-003 → TC-RND-012...013 → REQ-RND-003 → UFR-xxx-yyy]:
     * renderer_resize(NULL hCtx) must return ST_ERROR */
    UC_INFO("(INT-RND-003) Checking NULL parameter on renderer_resize()");
    eRet = renderer_resize(NULL, 800, 600);
    UC_TEST("[R] (TC-RND-012) renderer_resize(NULL) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-013) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));

    /* -- [RND]3. renderer_get_font_metrics rejects NULL params -- */
    /* INTENT[INT-RND-004 → TC-RND-014..019 → REQ-RND-004 → UFR-xxx-yyy]:
     * renderer_get_font_metrics() must return ST_ERROR when hCtx,
     * piCellW, or piCellH is NULL (checked independently) */
    UC_INFO("(INT-RND-004) Checking NULL parameters on renderer_get_font_metrics()");
    iW = 0; iH = 0;
    eRet = renderer_get_font_metrics(NULL, RENDERER_FONT_MONO, &iW, &iH);
    UC_TEST("[R] (TC-RND-014) renderer_get_font_metrics(NULL hCtx) "
            "-> ST_ERROR", eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-015) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));

    eRet = renderer_get_font_metrics((renderer_t)(void *)&g_dummy,
                                      RENDERER_FONT_MONO, NULL, &iH);
    UC_TEST("[R] (TC-RND-016) renderer_get_font_metrics(NULL piCellW) "
            "-> ST_ERROR", eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-017) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));

    eRet = renderer_get_font_metrics((renderer_t)(void *)&g_dummy,
                                      RENDERER_FONT_MONO, &iW, NULL);
    UC_TEST("[R] (TC-RND-018) renderer_get_font_metrics(NULL piCellH) "
            "-> ST_ERROR", eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-019) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));

    /* -- [RND]22. renderer_get_font_metrics_f rejects NULL params -- */
    /* INTENT[INT-RND-016 → TC-RND-083..088 → REQ-RND-004 → UFR-xxx-yyy]:
     * renderer_get_font_metrics_f() must return ST_ERROR when hCtx,
     * pfCellW, or pfCellH is NULL (checked independently) - float-
     * precision sibling of renderer_get_font_metrics() added while
     * fixing the edit_hex.c hex-row/cursor-overlay clipping bug found
     * 2026-07-29 (int truncation of the mono cell width). */
    {
        float fW = 0.0f, fH = 0.0f;

        UC_INFO("(INT-RND-016) Checking NULL parameters on "
                "renderer_get_font_metrics_f()");
        eRet = renderer_get_font_metrics_f(NULL, RENDERER_FONT_MONO,
                                            &fW, &fH);
        UC_TEST("[R] (TC-RND-083) renderer_get_font_metrics_f(NULL hCtx) "
                "-> ST_ERROR", eRet == ST_ERROR);
        UC_TEST("[N] (TC-RND-084) Trace log last [ERR] is NULL parameter",
                uc03_check_last_log_entry("[ERR ]", "NULL"));

        eRet = renderer_get_font_metrics_f((renderer_t)(void *)&g_dummy,
                                            RENDERER_FONT_MONO, NULL, &fH);
        UC_TEST("[R] (TC-RND-085) renderer_get_font_metrics_f(NULL "
                "pfCellW) -> ST_ERROR", eRet == ST_ERROR);
        UC_TEST("[N] (TC-RND-086) Trace log last [ERR] is NULL parameter",
                uc03_check_last_log_entry("[ERR ]", "NULL"));

        eRet = renderer_get_font_metrics_f((renderer_t)(void *)&g_dummy,
                                            RENDERER_FONT_MONO, &fW, NULL);
        UC_TEST("[R] (TC-RND-087) renderer_get_font_metrics_f(NULL "
                "pfCellH) -> ST_ERROR", eRet == ST_ERROR);
        UC_TEST("[N] (TC-RND-088) Trace log last [ERR] is NULL parameter",
                uc03_check_last_log_entry("[ERR ]", "NULL"));
    }

    /* -- [RND]24. renderer_measure_text rejects NULL params -- */
    /* INTENT[INT-RND-017 → TC-RND-089..092 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * renderer_measure_text() (UC34.1, used by widgets.c to size labels
     * to their text) must return ST_ERROR when hCtx, szText, pfWidth or
     * pfHeight is NULL (checked independently) */
    {
        float fW = 0.0f, fH = 0.0f;

        UC_INFO("(INT-RND-017) Checking NULL parameters on "
                "renderer_measure_text()");
        eRet = renderer_measure_text(NULL, "M", RENDERER_FONT_MONO,
                                     &fW, &fH);
        UC_TEST("[R] (TC-RND-089) renderer_measure_text(NULL hCtx) "
                "-> ST_ERROR", eRet == ST_ERROR);
        eRet = renderer_measure_text((renderer_t)(void *)&g_dummy, NULL,
                                     RENDERER_FONT_MONO, &fW, &fH);
        UC_TEST("[R] (TC-RND-090) renderer_measure_text(NULL szText) "
                "-> ST_ERROR", eRet == ST_ERROR);
        eRet = renderer_measure_text((renderer_t)(void *)&g_dummy, "M",
                                     RENDERER_FONT_MONO, NULL, &fH);
        UC_TEST("[R] (TC-RND-091) renderer_measure_text(NULL pfWidth) "
                "-> ST_ERROR", eRet == ST_ERROR);
        eRet = renderer_measure_text((renderer_t)(void *)&g_dummy, "M",
                                     RENDERER_FONT_MONO, &fW, NULL);
        UC_TEST("[R] (TC-RND-092) renderer_measure_text(NULL pfHeight) "
                "-> ST_ERROR", eRet == ST_ERROR);
    }
}

/* ------------------------------------------------------------------
 * Group 2: draw primitive guards
 * ------------------------------------------------------------------ */

/*
 * uc03_test_draw_guards() - begin/end_draw, fill_rect, draw_rect,
 *                            draw_line, draw_text reject NULL params
 *
 * Code Coverage:
 *   renderer.c:
 *   -- [RND]4. renderer_begin_draw rejects NULL params --
 *   -- [RND]5. renderer_end_draw rejects NULL hCtx --
 *   -- [RND]6. renderer_fill_rect rejects NULL params --
 *   -- [RND]7. renderer_draw_rect rejects NULL params --
 *   -- [RND]8. renderer_draw_line rejects NULL params --
 *   -- [RND]9. renderer_draw_text rejects NULL params --
 * 
 *   win_D2D.c: (platform-specific wrapper for Windows)
 *   -- [D2D]1. NULL parameter are rejected with ST_ERROR and log message --
 *   -- [D2D]2. NULL platform-specific context is rejected with ST_ERROR --    
 *   -- [D2D]4. NULL parameter are rejected with ST_ERROR and log message --
 *   -- [D2D]5. NULL platform-specific context is rejected with ST_ERROR --
 *   -- [D2D]7. NULL parameter are rejected with ST_ERROR and log message --
 *   -- [D2D]8. NULL platform-specific context is rejected with ST_ERROR --
 *   -- [D2D]10. NULL parameter are rejected with ST_ERROR and log message --
 *   -- [D2D]11. NULL platform-specific context is rejected with ST_ERROR --
 *   -- [D2D]13. NULL parameter are rejected with ST_ERROR and log message --
 *   -- [D2D]14. NULL platform-specific context is rejected with ST_ERROR --
 *   -- [D2D]16. NULL parameter are rejected with ST_ERROR and log message --
 *   -- [D2D]17. NULL platform-specific context is rejected with ST_ERROR --
 * 
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc03_test_draw_guards(void)
{
    renderer_color_t tColor = RENDERER_COLOR_WHITE;
    renderer_rect_t  tRect  = RENDERER_RECT(0, 0, 100, 20);
    st_error_t       eRet;

    printf("\n--- Test group 2: draw primitives guards ---\n");

    /* -- [RND]4. renderer_begin_draw rejects NULL params -- */
    /* -- [D2D]1. NULL parameter are rejected with ST_ERROR and log message -- */
    /* -- [D2D]2. NULL platform-specific context is rejected with ST_ERROR -- */
    /* INTENT[INT-RND-005 → TC-RND-020...025 → REQ-RND-005 → UFR-xxx-yyy]:
     * renderer_begin_draw(NULL) must return ST_ERROR, as well as valid but
     * not initialized renderer structure - Robustness of platform-specific
     * calls */
    UC_INFO("(INT-RND-005) Checking NULL parameters on renderer_begin_draw()");
    eRet = renderer_begin_draw(NULL, &tColor);
    UC_TEST("[R] (TC-RND-020) renderer_begin_draw(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-021) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_begin_draw((renderer_t)(void *)&g_dummy, NULL);
    UC_TEST("[R] (TC-RND-022) renderer_begin_draw(NULL ptBgColor) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-023) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_begin_draw((renderer_t)(void *)&g_dummy, &tColor);
    UC_TEST("[R] (TC-RND-024) renderer_begin_draw() with uninitialized renderer -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-025) Trace log last [ERR] is due to uninitialized renderer",
            uc03_check_last_log_entry("[ERR ]", "renderer not initialised"));
    
    /* -- [RND]5. renderer_end_draw rejects NULL hCtx -- */
    /* -- [D2D]4. NULL parameter are rejected with ST_ERROR and log message -- */
    /* -- [D2D]5. NULL platform-specific context is rejected with ST_ERROR -- */
    /* INTENT[INT-RND-006 → TC-RND-026...029 → REQ-RND-005 → UFR-xxx-yyy]:
     * renderer_end_draw(NULL) must return ST_ERROR, as well as valid but not
     * initialized renderer structure - robustness of the platform-specific call */
    UC_INFO("(INT-RND-006) Checking NULL parameters on renderer_end_draw()");
    eRet = renderer_end_draw(NULL);
    UC_TEST("[R] (TC-RND-026) renderer_end_draw(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-027) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_end_draw((renderer_t)(void *)&g_dummy);
    UC_TEST("[R] (TC-RND-028) renderer_end_draw() with uninitialized renderer",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-029) Trace log last [ERR] is due to uninitialized renderer",
            uc03_check_last_log_entry("[ERR ]", "renderer not initialised"));
    
    /* -- [RND]6. renderer_fill_rect rejects NULL params -- */
    /* -- [D2D]7. NULL parameter are rejected with ST_ERROR and log message -- */
    /* -- [D2D]8. NULL platform-specific context is rejected with ST_ERROR -- */
    /* INTENT[INT-RND-007 → TC-RND-030...037 → REQ-RND-005 → UFR-xxx-yyy]:
     * renderer_fill_rect(NULL) must return ST_ERROR */
    UC_INFO("(INT-RND-007) Checking NULL parameters on renderer_fill_rect()");
    eRet = renderer_fill_rect(NULL, &tRect, &tColor);
    UC_TEST("[R] (TC-RND-030) renderer_fill_rect(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-031) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_fill_rect((renderer_t)(void *)&g_dummy, NULL, &tColor);
    UC_TEST("[R] (TC-RND-032) renderer_fill_rect(NULL tRect) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-033) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_fill_rect((renderer_t)(void *)&g_dummy, &tRect, NULL);
    UC_TEST("[R] (TC-RND-034) renderer_fill_rect(NULL tColor) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-035) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_fill_rect((renderer_t)(void *)&g_dummy, &tRect, &tColor);
    UC_TEST("[R] (TC-RND-036) renderer_fill_rect() with unititialized renderer",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-037) Trace log last [ERR] is due to uninitialized renderer",
            uc03_check_last_log_entry("[ERR ]", "renderer not initialised"));
    
    /* -- [RND]7. renderer_draw_rect rejects NULL params -- */
    /* -- [D2D]10. NULL parameter are rejected with ST_ERROR and log message -- */
    /* -- [D2D]11. NULL platform-specific context is rejected with ST_ERROR -- */
    /* INTENT[INT-RND-008 → TC-RND-038...045 → REQ-RND-005 → UFR-xxx-yyy]:
     * renderer_draw_rect(NULL) must return ST_ERROR, as well as valid but not
     * initialized renderer structure - robustness of platform-specific calls */
    UC_INFO("(INT-RND-008) Checking NULL parameters on renderer_draw_rect()");
    eRet = renderer_draw_rect(NULL, &tRect, &tColor, 1.0f);
    UC_TEST("[R] (TC-RND-038) renderer_draw_rect(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-039) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_rect((renderer_t)(void *)&g_dummy, NULL, &tColor, 1.0f);
    UC_TEST("[R] (TC-RND-040) renderer_draw_rect(NULL tRect) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-041) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_rect((renderer_t)(void *)&g_dummy, &tRect, NULL, 1.0f);
    UC_TEST("[R] (TC-RND-042) renderer_draw_rect(NULL tColor) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-043) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_rect((renderer_t)(void *)&g_dummy, &tRect, &tColor, 1.0f);
    UC_TEST("[R] (TC-RND-044) renderer_draw_rect() with unitiliazed renderer",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-045) Trace log last [ERR] is due to uninitialized renderer",
            uc03_check_last_log_entry("[ERR ]", "renderer not initialised"));

    
    /* -- [RND]8. renderer_draw_line rejects NULL params -- */
    /* -- [D2D]13. NULL parameter are rejected with ST_ERROR and log message -- */
    /* -- [D2D]14. NULL platform-specific context is rejected with ST_ERROR -- */
    /* INTENT[INT-RND-009 → TC-RND-046...051 → REQ-RND-005 → UFR-xxx-yyy]:
     * renderer_draw_line(NULL) must return ST_ERROR, as well as valid but not
     * initialized renderer structure - robustness of platform-specific calls */
    UC_INFO("(INT-RND-009) Checking NULL parameters on renderer_draw_rect()");
    eRet = renderer_draw_line(NULL, 0, 0, 10, 10, &tColor, 1.0f);
    UC_TEST("[R] (TC-RND-046) renderer_draw_line(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-047) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_line((renderer_t)(void *)&g_dummy, 0, 0, 10, 10, NULL, 1.0f);
    UC_TEST("[R] (TC-RND-048) renderer_draw_line(NULL tColor) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-049) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_line((renderer_t)(void *)&g_dummy, 0, 0, 10, 10, &tColor, 1.0f);
    UC_TEST("[R] (TC-RND-050) renderer_draw_line() with unitiliazed renderer",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-051) Trace log last [ERR] is due to uninitialized renderer",
            uc03_check_last_log_entry("[ERR ]", "renderer not initialised"));
    
    /* -- [RND]9. renderer_draw_text rejects NULL params -- */
    /* -- [D2D]16. NULL parameter are rejected with ST_ERROR and log message -- */
    /* -- [D2D]17. NULL platform-specific context is rejected with ST_ERROR -- */
    /* INTENT[INT-RND-010 → TC-RND-052...061 → REQ-RND-005 → UFR-xxx-yyy]:
     * renderer_draw_text() must return ST_ERROR when hCtx or szText
     * is NULL (checked independently) */
    UC_INFO("(INT-RND-010) Checking NULL parameters on renderer_draw_rect()");
    eRet = renderer_draw_text(NULL, "test", &tRect, &tColor,
                               RENDERER_FONT_MONO, RENDERER_ALIGN_LEFT);
    UC_TEST("[R] (TC-RND-052) renderer_draw_text(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-053) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_text((renderer_t)(void *)&g_dummy, NULL, &tRect,
                               &tColor, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
    UC_TEST("[R] (TC-RND-054) renderer_draw_text(NULL szText) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-055) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_text((renderer_t)(void *)&g_dummy, "text", NULL,
                               &tColor, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
    UC_TEST("[R] (TC-RND-056) renderer_draw_text(NULL tRect) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-057) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_text((renderer_t)(void *)&g_dummy, "text", &tRect,
                               NULL, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
    UC_TEST("[R] (TC-RND-058) renderer_draw_text(NULL tColor) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-059) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL"));
    eRet = renderer_draw_text((renderer_t)(void *)&g_dummy, "text", &tRect,
                               &tColor, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
    UC_TEST("[R] (TC-RND-060) renderer_draw_text() with unitiliazed renderer",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-RND-061) Trace log last [ERR] is due to uninitialized renderer",
            uc03_check_last_log_entry("[ERR ]", "renderer not initialised"));
        
}

/* ------------------------------------------------------------------
 * Group 3: real window & D2D spy (auto) + remaining visual (manual)
 * ------------------------------------------------------------------ */

/* Persistent renderer handle for the paint callback */
static renderer_t g_uc03_hR = NULL;

static void uc03_paint_cb(gui_window_t   hWnd,
                            gui_event_t   *ptEvent,
                            void          *pCtx)
{
    renderer_color_t tBg     = {0.19f, 0.19f, 0.44f, 1.0f};
    renderer_color_t tGreen  = RENDERER_COLOR_GREEN;
    renderer_color_t tCyan   = RENDERER_COLOR_CYAN;
    renderer_color_t tYellow = RENDERER_COLOR_YELLOW;
    renderer_color_t tWhite  = RENDERER_COLOR_WHITE;
    renderer_rect_t  tRect;
    int              iW;
    int              iH;

    (void)pCtx;

    if (ptEvent->eType == GUI_EVT_PAINT || ptEvent->eType == GUI_EVT_RESIZE)
    {
        if (g_uc03_hR == NULL)
            renderer_create(hWnd, &g_uc03_hR);
        if (g_uc03_hR == NULL)
            return;

        gui_get_size(hWnd, &iW, &iH);
        tRect.fX = 0.0f;  tRect.fY = 0.0f;
        tRect.fW = (float)iW; tRect.fH = (float)iH;
        renderer_begin_draw(g_uc03_hR, &tBg);

        tRect.fX = 20.0f; tRect.fY =  20.0f;
        tRect.fW = 200.0f; tRect.fH =  80.0f;
        renderer_fill_rect(g_uc03_hR, &tRect, &tGreen);

        tRect.fX = 20.0f; tRect.fY = 120.0f;
        tRect.fW = 200.0f; tRect.fH =  80.0f;
        renderer_draw_rect(g_uc03_hR, &tRect, &tCyan, 2.0f);

        renderer_draw_line(g_uc03_hR, 20, 220, 200, 300, &tYellow, 3.0f);

        tRect.fX = 20.0f;  tRect.fY = 320.0f;
        tRect.fW = 380.0f; tRect.fH =  30.0f;
        renderer_draw_text(g_uc03_hR, "ST4Ever UC3", &tRect, &tWhite,
                            RENDERER_FONT_MONO, RENDERER_ALIGN_LEFT);

        renderer_end_draw(g_uc03_hR);
    }
    else if (ptEvent->eType == GUI_EVT_CLOSE)
    {
        if (g_uc03_hR != NULL)
            renderer_destroy(&g_uc03_hR);
    }
}

/*
 * uc03_win_test_visual() - Open a real window, let uc03_paint_cb() run
 * the renderer draw calls, then assert the spy buffer from win_D2D.c
 *
 * Code Coverage:
 *   win_D2D.c: (platform-specific wrapper for Windows)
 *    -- [D2D]3. Call D2D primitives BeginDraw & Clear --
 *    -- [D2D]9. Call D2D Primitive FillRectangle -- 
 *    -- [D2D]12. Call D2D Primitive DrawRectangle --
 *    -- [D2D]15. Call D2D Primitive DrawLine -- 
 *    -- [D2D]18. Draw text manages MONO FONT or UI internal font -- 
 *    -- [D2D]19. Draw text manages Text Alignment -- 
 *    -- [D2D]20. Call D2D Primitive DrawText --
 *    -- [D2D]21. Spy parameters sent to Win D2D DrawText --
 *    -- [D2D]22. Spy parameters sent to Win D2D Clear --
 *    -- [D2D]23. Spy parameters sent to Win D2D FillRectangle --
 *    -- [D2D]24. Spy parameters sent to Win D2D DrawRectangle --
 *    -- [D2D]25. Spy parameters sent to Win D2D DrawLine --
 *    -- [SPY]1. Resets the spies pointers and counter --
 *    -- [SPY]2. Free memory for each allocated spy --
 *    -- [SPY]4. Add a new spy into the ring buffer -- 
 *    -- [SPY]5. Create a new spy of type ST_WIN_D2D_SPY_DT --
 *    -- [SPY]7. Look for last spy of corresponding type, if index is -1 --
 *    -- [SPY]9. Create a new spy of type ST_WIN_D2D_SPY_CLR --
 *    -- [SPY]10. Create a new spy of type ST_WIN_D2D_SPY_FR --
 *    -- [SPY]11. Create a new spy of type ST_WIN_D2D_SPY_DR --
 *    -- [SPY]12. Create a new spy of type ST_WIN_D2D_SPY_DL -- 
 * 
 *   gui.c:
 *    -- [GUI]6. NULL pointers leads to ST_ERROR and message in log file --   
 *    -- [GUI]7. Opening a window without GUI initialized returns ST_ERROR --
 *    -- [GUI]8. Create an OS window & add it in the GUI context structure --
 *    -- [GUI]11. Create a new entry & increment number of windows --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc03_test_visual(void)
{
    gui_wnd_desc_t      tDesc;
    gui_window_t         hWnd;
    st_error_t           eRet;
    struct gui_window_s *ptWnd = NULL;
    gui_context_t* ptGUICtx = (gui_context_t*)gui_init();
    
    // Windows specific pointer for D2D spies
#ifdef ST_PLATFORM_WINDOWS
    win_d2d_ctx_t *ptD2D = NULL;
    ptGUICtx->bActiveSpies = ST_TRUE;
#endif

    printf("\n--- Test group 3: real window - D2D spy + visual ---\n");

    /* setup the test window */
    memset(&tDesc, 0, sizeof(tDesc));
    tDesc.szTitle  = "ST4Ever - UC3 D2D Renderer";
    tDesc.eType    = GUI_WND_DIR;
    tDesc.pfnEvent = uc03_paint_cb;
    tDesc.pUserCtx = NULL;
    hWnd = NULL;
    
    /* -- [GUI]6. NULL pointers leads to ST_ERROR and message in log file -- */
    /* INTENT[INT-GUI-004 → TC-GUI-008...011 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * gui_open_window() must return ST_ERROR when ptDesc or phWnd
     * is NULL (checked independently) */
    UC_INFO("(INT-GUI-004) Checking NULL parameters on gui_open_window()");
    eRet = gui_open_window(NULL, &hWnd);
    UC_TEST("[R] (TC-GUI-008) gui_open_window(NULL ptDesc) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-GUI-009) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL parameter"));
    eRet = gui_open_window(&tDesc, NULL);
    UC_TEST("[R] (TC-GUI-010) gui_open_window(NULL phWnd) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-GUI-011) Trace log last [ERR] is NULL parameter",
            uc03_check_last_log_entry("[ERR ]", "NULL parameter"));
    
    /* -- [GUI]7. Opening a window without GUI initialized returns ST_ERROR -- */
    /* INTENT[INT-GUI-005 → TC-GUI-012...013 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * gui_open_window() returns ST_ERROR when GUI is not initialized */
    ptGUICtx->bInit = ST_FALSE;
    UC_INFO("(INT-GUI-005) Checking GUI initialization before opening a window");
    eRet = gui_open_window(&tDesc, &hWnd);
    UC_TEST("[R] (TC-GUI-012) gui_open_window() with unitiliazed GUI",
            eRet == ST_ERROR);
    UC_TEST("[N] (TC-GUI-013) Trace log last [ERR] is due to uninitialized GUI",
            uc03_check_last_log_entry("[ERR ]", "called before gui_init"));
    ptGUICtx->bInit = ST_TRUE;

    /* -- [GUI]8. Create an OS window & add it in the GUI context structure -- */
    /* -- [GUI]11. Create a new entry & increment number of windows -- */
    /* INTENT[INT-GUI-006 → TC-GUI-014...017 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * gui_open_window() returns ST_NO_ERROR after creation of an OS window,
     * the window pointer is initialized, as well as the GUI context */
    UC_CHECK("(INT-GUI-006) [Chk] gui_open_window() returns the window pointer"
              , gui_open_window(&tDesc, &hWnd));
    platform_sleep_ms(200);  // Let the window paint itself completely
    UC_TEST("[N] (TC-GUI-014) Window pointer is not NULL", hWnd != NULL);
    UC_TEST("[N] (TC-GUI-015) Last window added in gui_context_t is correct", 
        ptGUICtx->uiLastOpenWindow < GUI_MAX_WINDOWS);
    
    if (ptGUICtx->uiLastOpenWindow < GUI_MAX_WINDOWS)
    {
        ptWnd = ptGUICtx->aptWnd[ptGUICtx->uiLastOpenWindow];
        UC_TEST("[N] (TC-GUI-016) gui_context_t is updated with the new window",
                ptWnd != NULL);
        if (ptWnd)
        {
            UC_TEST("[N] (TC-GUI-017) Created window is open",
                ptWnd->bOpen == ST_TRUE);
            UC_TEST("[N] (TC-GUI-018) Pointer to related renderer is valid",
                ptWnd->ptRenderer != NULL);

#ifdef ST_PLATFORM_WINDOWS
            if (ptWnd->ptRenderer)
            {
                renderer_t ptRenderer = (renderer_t)ptWnd->ptRenderer;
                if (ptRenderer->pPlatform)
                {
                    gIsObject = ST_FALSE;
                    ptD2D = ptRenderer->pPlatform;
                    UC_CHECK_OBJ(ptD2D, ST_WIN_D2D_CTX);
                    UC_TEST("[N] (TC-GUI-019) Check renderer object is retrieved",
                        gIsObject == ST_TRUE);
                } else printf("  [SKIP] (TC-GUI-019) Pointer to Win D2D check failed\n\n"); 
            } else printf("  [SKIP] (TC-GUI-019) Pointer to renderer check failed\n\n"); 
#else
            printf("  [SKIP] (TC-GUI-019) --> Add here a platform specific test <--");
#endif
        } else printf("  [SKIP] (TC-GUI-017...019) Pointer to last window check failed\n\n"); 
    } else printf("  [SKIP] (TC-GUI-016...019) Last added window check failed\n\n"); 

    
#ifdef ST_PLATFORM_WINDOWS
    if (ptD2D)
    {
        /* -- [SPY]1. Resets the spies pointers and counter -- */
        /* -- [SPY]4. Add a new spy into the ring buffer -- */
        /* -- [SPY]2. Free memory for each allocated spy -- */
        /* INTENT[INT-SPY-001 → TC-SPY-001..007 → REQ-xxx-yyy → UFR-xxx-yyy]:
        * Make use of the D2D spies to look into internal parameters sent to
        * the Windows D2D rendering backend */
        UC_INFO("(INT-SPY-001) Check D2D spy framework");
        UC_CHECK("(INT-SPY-001) [Chk] Initialize the spies ring buffer", 
                win_D2D_spy_reset(ptD2D));
        UC_TEST("[N] (TC-SPY-001) First spy pointer is NULL",
                ptD2D->pD2DSpies[0] == NULL);
        UC_TEST("[N] (TC-SPY-002) Spy counter is reset",
                ptD2D->uiSpiesCount == 0);
    
        gui_invalidate(hWnd);
        platform_sleep_ms(100);  // Let the window paint itself completely
    
        UC_TEST("[N] (TC-SPY-003) After gui_invalidate(), first spy pointer is NOT NULL",
                ptD2D->pD2DSpies[0] != NULL);
        UC_TEST("[N] (TC-SPY-004) Spy counter is above zero",
                ptD2D->uiSpiesCount > 0);
        UC_CHECK_OBJ(ptD2D->pD2DSpies[0], ST_WIN_D2D_SPY_CLR);
        UC_TEST("[N] (TC-SPY-005) Type of spy is ST_WIN_D2D_SPY_CLR (always start with BeginDraw)",
                gIsObject == ST_TRUE);
        
        win_D2D_spy_reset(ptD2D);
        
        UC_TEST("[N] (TC-SPY-006) Reset again => first spy pointer is NULL",
                ptD2D->pD2DSpies[0] == NULL);
        UC_TEST("[N] (TC-SPY-007) Spy counter is reset",
                ptD2D->uiSpiesCount == 0);
    
        gui_invalidate(hWnd);
        platform_sleep_ms(100);  // Let the window paint itself completely
    
        /* -- [D2D]18. Draw text manages MONO FONT or UI internal font -- */
        /* -- [D2D]19. Draw text manages Text Alignment -- */
        /* -- [D2D]20. Call D2D Primitive DrawText -- */
        /* -- [D2D]21. Spy parameters sent to Win D2D DrawText -- */
        /* -- [SPY]5. Create a new spy of type ST_WIN_D2D_SPY_DT -- */
        /* -- [SPY]7. Look for last spy of corresponding type, if index is -1 -- */
        /* INTENT[INT-RND-011 → TC-RND-062..069 → REQ-xxx-yyy → UFR-xxx-yyy]:
        * the draw_text spy capture records the parameters sent to win D2D
        * DrawText function.
        * uc03_paint_cb() is called when Windows fires repaint events.*/
        UC_INFO("(INT-RND-011) Spying text draw after window's repaint event");
        
        const win_D2D_spy_draw_text_t* ptTxtSpy = 
        (win_D2D_spy_draw_text_t*)win_D2D_get_spy(-1, ptD2D, ST_WIN_D2D_SPY_DT);
        
        UC_TEST("[N] (TC-RND-062) There is at least a DrawText Spy captured",
                ptTxtSpy != NULL);
        if (ptTxtSpy)
        {
            UC_TEST("[N] (TC-RND-063) Spied text is \"ST4Ever UC3\"",
                wcsstr(ptTxtSpy->wcText, L"ST4Ever UC3") != NULL);
            UC_TEST("[N] (TC-RND-064) Spied text length is 11",
                ptTxtSpy->uiLen == 11);
            UC_TEST("[N] (TC-RND-065) captured font/alignment: MONO/LEFT",
                ptTxtSpy->eFontId == RENDERER_FONT_MONO
                && ptTxtSpy->eAlign  == RENDERER_ALIGN_LEFT);
            UC_TEST("[N] (TC-RND-066) captured rect matches (20,320,380,30)",
                ptTxtSpy->tRect.fX == 20.0f  && ptTxtSpy->tRect.fY   == 320.0f
                && ptTxtSpy->tRect.fW == 380.0f && ptTxtSpy->tRect.fH   ==  30.0f);
            UC_TEST("[N] (TC-RND-067) captured colour is white",
                ptTxtSpy->tColor.r == 1.0f && ptTxtSpy->tColor.g == 1.0f
                && ptTxtSpy->tColor.b == 1.0f && ptTxtSpy->tColor.a == 1.0f);
            UC_TEST("[N] (TC-RND-068) Text Clip option is CLIP",
                ptTxtSpy->eClip == RENDERER_TEXT_OPT_CLIP);
            UC_TEST("[N] (TC-RND-069) Text Measuring is Natural",
                ptTxtSpy->eMeasure == RENDERER_MEASURING_NATURAL);    
        } else printf("  [SKIP] (TC-RND-063...069) No Corresponding spy found\n\n");

        /* -- [D2D]3. Call D2D primitives BeginDraw & Clear -- */
        /* -- [D2D]22. Spy parameters sent to Win D2D Clear -- */
        /* -- [SPY]9. Create a new spy of type ST_WIN_D2D_SPY_CLR -- */
        /* -- [SPY]7. Look for last spy of corresponding type, if index is -1 -- */
        /* INTENT[INT-RND-012 → TC-RND-070..071 → REQ-XXX-yyy → UFR-xxx-yyy]:
        * Renderer clear function clears the rendering area with a background 
        * color - Spy parameters set in uc03_paint_cb callback */
        UC_INFO("(INT-RND-012) Spying begin draw after window's repaint event");
        
        const win_D2D_spy_clear_t* ptClrSpy = 
                (win_D2D_spy_clear_t*)win_D2D_get_spy(-1, ptD2D, ST_WIN_D2D_SPY_CLR);
        
        UC_TEST("[N] (TC-RND-070) There is at least a Clear Spy captured",
                ptClrSpy != NULL);
        if (ptClrSpy)
        {
            UC_TEST("[N] (TC-RND-071) Background color is the one from uc03_paint_cb()",
                ptClrSpy->tColor.r == 0.19f && ptClrSpy->tColor.g == 0.19f
                && ptClrSpy->tColor.b == 0.44f && ptClrSpy->tColor.a == 1.0f);
        } else printf("  [SKIP] (TC-RND-071) No Corresponding spy found\n\n"); 

        /* -- [D2D]9. Call D2D Primitive FillRectangle -- */
        /* -- [D2D]23. Spy parameters sent to Win D2D FillRectangle -- */
        /* -- [SPY]10. Create a new spy of type ST_WIN_D2D_SPY_FR -- */
        /* -- [SPY]7. Look for last spy of corresponding type, if index is -1 -- */
        /* INTENT[INT-RND-013 → TC-RND-072..074 → REQ-xxx-yyy → UFR-xxx-yyy]:
        * Renderer fill rectangle function paints a rectangle area with a solid brush 
        * color - Check last spy parameters set in uc03_paint_cb callback */
        UC_INFO("(INT-RND-013) Spying fill rectangle after window's repaint event");
        
        const win_D2D_spy_fill_rectangle_t* ptFillSpy = 
        (win_D2D_spy_fill_rectangle_t*)win_D2D_get_spy(-1, ptD2D, ST_WIN_D2D_SPY_FR);
        
        UC_TEST("[N] (TC-RND-072) There is at least a Fill Rectangle Spy captured",
                ptFillSpy != NULL);
        if (ptFillSpy)
        {
            UC_TEST("[N] (TC-RND-073) captured rect matches (20,20,200,80)",
                ptFillSpy->tRect.fX == 20.0f  && ptFillSpy->tRect.fY   == 20.0f
                && ptFillSpy->tRect.fW == 200.0f && ptFillSpy->tRect.fH   ==  80.0f);
            UC_TEST("[N] (TC-RND-074) Rectangle color is green, as per uc03_paint_cb()",
                ptFillSpy->tColor.r == 0.00f && ptFillSpy->tColor.g == 0.85f
                && ptFillSpy->tColor.b == 0.20f && ptFillSpy->tColor.a == 1.0f);
        } else printf("  [SKIP] (TC-RND-073...074) No Corresponding spy found\n\n"); 

        /* -- [D2D]12. Call D2D Primitive DrawRectangle -- */
        /* -- [D2D]24. Spy parameters sent to Win D2D DrawRectangle -- */
        /* -- [SPY]11. Create a new spy of type ST_WIN_D2D_SPY_DR -- */
        /* -- [SPY]7. Look for last spy of corresponding type, if index is -1 -- */
        /* INTENT[INT-RND-014 → TC-RND-075..078 → REQ-xxx-yyy → UFR-xxx-yyy]:
        * Renderer draw rectangle function paints a rectangle with a solid brush 
        * color - Check last spy parameters set in uc03_paint_cb callback */
        UC_INFO("(INT-RND-014) Spying draw rectangle after window's repaint event");
        
        const win_D2D_spy_draw_rectangle_t* ptRectSpy = 
        (win_D2D_spy_draw_rectangle_t*)win_D2D_get_spy(-1, ptD2D, ST_WIN_D2D_SPY_DR);
        
        UC_TEST("[N] (TC-RND-075) There is at least a draw Rectangle Spy captured",
                ptRectSpy != NULL);
        if (ptRectSpy)
        {
            UC_TEST("[N] (TC-RND-076) captured rect matches (20,120,200,80)",
                ptRectSpy->tRect.fX == 20.0f  && ptRectSpy->tRect.fY   == 120.0f
                && ptRectSpy->tRect.fW == 200.0f && ptRectSpy->tRect.fH   ==  80.0f);
            UC_TEST("[N] (TC-RND-077) Rectangle color is cyan, as per uc03_paint_cb()",
                ptRectSpy->tColor.r == 0.00f && ptRectSpy->tColor.g == 0.85f
                && ptRectSpy->tColor.b == 0.85f && ptRectSpy->tColor.a == 1.0f);
            UC_TEST("[N] (TC-RND-078) Stroke width is 2.0f, as per uc03_paint_cb()",
                ptRectSpy->fStroke == 2.0f);
        } else printf("  [SKIP] (TC-RND-076...078) No Corresponding spy found\n\n"); 

        /* -- [D2D]15. Call D2D Primitive DrawLine -- */
        /* -- [D2D]25. Spy parameters sent to Win D2D DrawLine -- */
        /* -- [SPY]12. Create a new spy of type ST_WIN_D2D_SPY_DL -- */
        /* -- [SPY]7. Look for last spy of corresponding type, if index is -1 -- */
        /* INTENT[INT-RND-015 → TC-RND-079..082 → REQ-xxx-yyy → UFR-xxx-yyy]:
        * Renderer line function paints a line between 2 points with a solid brush 
        * color - Check last spy parameters set in uc03_paint_cb callback */
        UC_INFO("(INT-RND-015) Spying draw line after window's repaint event");
        
        const win_D2D_spy_draw_line_t* ptLineSpy = 
        (win_D2D_spy_draw_line_t*)win_D2D_get_spy(-1, ptD2D, ST_WIN_D2D_SPY_DL);
        
        UC_TEST("[N] (TC-RND-079) There is at least a Draw line Spy captured",
                ptLineSpy != NULL);
        if (ptLineSpy)
        {
            UC_TEST("[N] (TC-RND-080) Line points from (20,220) to (200,300)",
                ptLineSpy->fX1 == 20.0f  && ptLineSpy->fY1   == 220.0f
                && ptLineSpy->fX2 == 200.0f && ptLineSpy->fY2   ==  300.0f);
            UC_TEST("[N] (TC-RND-081) Line color is yellow, as per uc03_paint_cb()",
                ptLineSpy->tColor.r == 0.95f && ptLineSpy->tColor.g == 0.90f
                && ptLineSpy->tColor.b == 0.10f && ptLineSpy->tColor.a == 1.0f);
            UC_TEST("[N] (TC-RND-082) Stroke width is 3.0f, as per uc03_paint_cb()",
                ptLineSpy->fStroke == 3.0f);
        } else printf("  [SKIP] (TC-RND-079...082) No Corresponding spy found\n\n"); 
    }
#endif
    
    gui_close_window(hWnd);
    hWnd = NULL;
}

/* ------------------------------------------------------------------
 * Widgets sandbox (UC34.1) - common helpers
 *
 * use_case_03.c is the widgets sandbox (Tonton Marcel, 2026-11-11):
 * widgets are tested here outside of any ST4Ever GUI - API robustness,
 * overlap, clipping at a container or window edge, truncation, and the
 * real drawing through the D2D spies (R27).
 * ------------------------------------------------------------------ */

/* Renderer stand-in for the window-less groups: a zeroed renderer_s,
 * pPlatform == NULL. widget_layout() only calls the renderer to measure
 * WID_SIZE_FIT labels, so a tree of FIXED labels (and FIT rows, sized
 * from their children) lays out without any window; a FIT label makes
 * the measure fail on purpose ([D2D]27). */
static struct renderer_s g_uc03_tFakeR;

/* Float comparison for layout values computed by DirectWrite */
static int uc03_feq(float fA, float fB)
{
    float fD;

    fD = fA - fB;
    return (fD < 0.01f && fD > -0.01f);
}

/* Build a mono style: white text, given background/border/padding */
static wid_style_t uc03_wid_style(renderer_color_t tBg,
                                  renderer_color_t tBorder,
                                  float            fBorderW,
                                  float            fPad)
{
    wid_style_t      tS;
    renderer_color_t tWhite = RENDERER_COLOR_WHITE;

    memset(&tS, 0, sizeof(tS));
    tS.tBg          = tBg;
    tS.tFg          = tWhite;
    tS.tBorder      = tBorder;
    tS.fBorderWidth = fBorderW;
    tS.eFont        = RENDERER_FONT_MONO;
    tS.fPadding     = fPad;
    return tS;
}

/* ------------------------------------------------------------------
 * Group 4: widgets sandbox without a window (UC34.1)
 * ------------------------------------------------------------------ */

/*
 * uc03_test_wid_create() - root/row/label creation, default style,
 *                          UTF-8 safe text truncation, set_text
 *
 * Code Coverage:
 *   widgets.c:
 *   -- [WID]1. GUARD: reject NULL ptRect/pptRoot --
 *   -- [WID]2. STEP: allocate the root, transparent default style,
 *      fixed size --
 *   -- [WID]3. GUARD: reject NULL ptRect/pptRow, invalid size mode,
 *      spacing < 0 --
 *   -- [WID]4. STEP: allocate the row, apply style (NULL = default)
 *      and spacing --
 *   -- [WID]5. GUARD: reject NULL szText/ptRect/pptLabel, invalid
 *      size mode --
 *   -- [WID]6. STEP: allocate the label, apply style (NULL = default)
 *      and text --
 *   -- [WID]7. GUARD: reject NULL params or a non-label widget --
 *   -- [WID]8. STEP: copy the new text (UTF-8 safe truncation) --
 *   -- [WID]9. DISPATCH BRANCH: text fits -> copied as is --
 *   -- [WID]10. DISPATCH BRANCH: too long -> cut back to a UTF-8
 *      char boundary --
 *   -- [WID]11. DISPATCH BRANCH: NULL style -> default style, else
 *      the caller's style --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc03_test_wid_create(void)
{
    wid_root_t       *ptRoot = NULL;
    wid_row_t        *ptRow  = NULL;
    wid_label_t      *ptLbl  = NULL;
    wid_label_t      *ptLbl2 = NULL;
    renderer_rect_t   tRect  = RENDERER_RECT(20, 30, 40, 50);
    renderer_color_t  tBlue  = RENDERER_COLOR_BLUE;
    renderer_color_t  tYel   = RENDERER_COLOR_YELLOW;
    wid_style_t       tStyle;
    st_error_t        eRet;
    char              szLong[700];
    size_t            uiLen;
    int               i;

    printf("\n--- Test group 4a: widgets creation (no window) ---\n");
    tStyle = uc03_wid_style(tBlue, tYel, 5.0f, 2.0f);

    /* -- [WID]1. GUARD: reject NULL ptRect/pptRoot -- */
    /* -- [WID]2. STEP: allocate the root, transparent default style,
     * fixed size -- */
    /* -- [WID]11. DISPATCH BRANCH: NULL style -> default style, else
     * the caller's style -- */
    /* INTENT[INT-WID-001 → TC-WID-001..006 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_root_create() rejects NULL parameters; on success the root
     * is a registered ST_WID_ROOT_T object that keeps the given bounds,
     * is visible, has no parent nor child, and is transparent (it never
     * paints over the content of the view that owns the window) */
    UC_INFO("(INT-WID-001) Root widget creation");
    eRet = widget_root_create(NULL, &ptRoot);
    UC_TEST("[R] (TC-WID-001) widget_root_create(NULL ptRect) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_root_create(&tRect, NULL);
    UC_TEST("[R] (TC-WID-002) widget_root_create(NULL pptRoot) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_CHECK("(INT-WID-001) [Chk] widget_root_create() succeeds",
             widget_root_create(&tRect, &ptRoot));
    gIsObject = ST_FALSE;
    if (ptRoot != NULL)
    {
        UC_CHECK_OBJ(ptRoot, ST_WID_ROOT_T);
    }
    UC_TEST("[N] (TC-WID-003) root is an ST_WID_ROOT_T object",
            gIsObject == ST_TRUE);
    if (gIsObject)
    {
        wid_widget_t *ptW = WID_BASE(ptRoot);

        UC_TEST("[N] (TC-WID-004) root keeps the given bounds",
                ptW->tRect.fX == 20.0f && ptW->tRect.fY == 30.0f
                && ptW->tRect.fW == 40.0f && ptW->tRect.fH == 50.0f);
        UC_TEST("[N] (TC-WID-005) root is visible, no parent, no child",
                ptW->bVisible == ST_TRUE && ptW->ptParent == NULL
                && ptW->ptFirstChild == NULL);
        UC_TEST("[N] (TC-WID-006) root is transparent, without border",
                ptW->tStyle.tBg.a == 0.0f && ptW->tStyle.fBorderWidth <= 0.0f);
    } else printf("  [SKIP] (TC-WID-004...006) root not created\n\n");

    /* -- [WID]5. GUARD: reject NULL szText/ptRect/pptLabel, invalid
     * size mode -- */
    /* INTENT[INT-WID-002 → TC-WID-007..010 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_label_create() rejects a NULL text, rect or output pointer
     * and an unknown size mode */
    UC_INFO("(INT-WID-002) Label creation - invalid parameters");
    eRet = widget_label_create(NULL, &tStyle, WID_SIZE_FIT, &tRect, &ptLbl);
    UC_TEST("[R] (TC-WID-007) widget_label_create(NULL szText) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_label_create("Lbl", &tStyle, WID_SIZE_FIT, NULL, &ptLbl);
    UC_TEST("[R] (TC-WID-008) widget_label_create(NULL ptRect) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_label_create("Lbl", &tStyle, WID_SIZE_FIT, &tRect, NULL);
    UC_TEST("[R] (TC-WID-009) widget_label_create(NULL pptLabel) -> "
            "ST_ERROR", eRet == ST_ERROR);
    eRet = widget_label_create("Lbl", &tStyle, (wid_size_mode_t)7, &tRect,
                               &ptLbl);
    UC_TEST("[R] (TC-WID-010) widget_label_create(size mode 7) -> ST_ERROR",
            eRet == ST_ERROR && ptLbl == NULL);

    /* -- [WID]6. STEP: allocate the label, apply style (NULL = default)
     * and text -- */
    /* -- [WID]9. DISPATCH BRANCH: text fits -> copied as is -- */
    /* INTENT[INT-WID-003 → TC-WID-011..015 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a NULL style gives the default style (transparent, no border,
     * near-white mono text) - the contract announced by the former
     * INT-WID-002, whose test wrongly expected ST_ERROR; a given style
     * is copied; a short text is stored as is */
    UC_INFO("(INT-WID-003) Label creation - default and given style");
    UC_CHECK("(INT-WID-003) [Chk] label with NULL style (default)",
             widget_label_create("My Label", NULL, WID_SIZE_FIT, &tRect,
                                 &ptLbl));
    gIsObject = ST_FALSE;
    if (ptLbl != NULL)
    {
        UC_CHECK_OBJ(ptLbl, ST_WID_LBL_T);
    }
    UC_TEST("[N] (TC-WID-011) label is an ST_WID_LBL_T object",
            gIsObject == ST_TRUE);
    if (gIsObject)
    {
        wid_widget_t *ptW = WID_BASE(ptLbl);

        UC_TEST("[N] (TC-WID-012) NULL style -> transparent, no border, "
                "near-white mono text",
                ptW->tStyle.tBg.a == 0.0f && ptW->tStyle.fBorderWidth == 0.0f
                && ptW->tStyle.tFg.r == 0.95f
                && ptW->tStyle.eFont == RENDERER_FONT_MONO);
        UC_TEST("[N] (TC-WID-013) text stored as is, size mode FIT",
                strcmp(ptLbl->szText, "My Label") == 0
                && ptW->eSizeMode == WID_SIZE_FIT);
    } else printf("  [SKIP] (TC-WID-012...013) label not created\n\n");

    UC_CHECK("(INT-WID-003) [Chk] label with a given style",
             widget_label_create("Styled", &tStyle, WID_SIZE_FIXED, &tRect,
                                 &ptLbl2));
    if (ptLbl2 != NULL)
    {
        wid_widget_t *ptW = WID_BASE(ptLbl2);

        UC_TEST("[N] (TC-WID-014) given style copied (blue, border 5, "
                "padding 2)",
                ptW->tStyle.tBg.b == 0.95f && ptW->tStyle.tBg.a == 1.0f
                && ptW->tStyle.fBorderWidth == 5.0f
                && ptW->tStyle.fPadding == 2.0f);
        UC_TEST("[N] (TC-WID-015) bounds are {20, 30, 40, 50}",
                ptW->tRect.fX == 20.0f && ptW->tRect.fY == 30.0f
                && ptW->tRect.fW == 40.0f && ptW->tRect.fH == 50.0f);
    } else printf("  [SKIP] (TC-WID-014...015) label not created\n\n");

    /* -- [WID]3. GUARD: reject NULL ptRect/pptRow, invalid size mode,
     * spacing < 0 -- */
    /* INTENT[INT-WID-004 → TC-WID-016..019 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_row_create() rejects a NULL rect or output pointer, an
     * unknown size mode and a negative spacing */
    UC_INFO("(INT-WID-004) Row creation - invalid parameters");
    eRet = widget_row_create(NULL, WID_SIZE_FIT, NULL, 4.0f, &ptRow);
    UC_TEST("[R] (TC-WID-016) widget_row_create(NULL ptRect) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_row_create(NULL, WID_SIZE_FIT, &tRect, 4.0f, NULL);
    UC_TEST("[R] (TC-WID-017) widget_row_create(NULL pptRow) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_row_create(NULL, (wid_size_mode_t)-1, &tRect, 4.0f,
                             &ptRow);
    UC_TEST("[R] (TC-WID-018) widget_row_create(size mode -1) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_row_create(NULL, WID_SIZE_FIT, &tRect, -1.0f, &ptRow);
    UC_TEST("[R] (TC-WID-019) widget_row_create(spacing -1) -> ST_ERROR",
            eRet == ST_ERROR && ptRow == NULL);

    /* -- [WID]4. STEP: allocate the row, apply style (NULL = default)
     * and spacing -- */
    /* -- [WID]11. DISPATCH BRANCH: NULL style -> default style, else
     * the caller's style -- */
    /* INTENT[INT-WID-005 → TC-WID-020..021 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a row is an ST_WID_ROW_T object keeping its spacing; a NULL style
     * gives the default (transparent) style */
    UC_INFO("(INT-WID-005) Row creation");
    UC_CHECK("(INT-WID-005) [Chk] widget_row_create() succeeds",
             widget_row_create(NULL, WID_SIZE_FIT, &tRect, 4.0f, &ptRow));
    gIsObject = ST_FALSE;
    if (ptRow != NULL)
    {
        UC_CHECK_OBJ(ptRow, ST_WID_ROW_T);
    }
    UC_TEST("[N] (TC-WID-020) row is an ST_WID_ROW_T object",
            gIsObject == ST_TRUE);
    UC_TEST("[N] (TC-WID-021) row keeps spacing 4, default style",
            ptRow != NULL && ptRow->fSpacing == 4.0f
            && WID_BASE(ptRow)->tStyle.tBg.a == 0.0f);

    /* -- [WID]7. GUARD: reject NULL params or a non-label widget -- */
    /* INTENT[INT-WID-006 → TC-WID-022..024 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_label_set_text() rejects a NULL label, a NULL text and a
     * widget that is not a label */
    UC_INFO("(INT-WID-006) Label text update - invalid parameters");
    eRet = widget_label_set_text(NULL, "x");
    UC_TEST("[R] (TC-WID-022) widget_label_set_text(NULL ptLabel) -> "
            "ST_ERROR", eRet == ST_ERROR);
    eRet = widget_label_set_text(ptLbl, NULL);
    UC_TEST("[R] (TC-WID-023) widget_label_set_text(NULL szText) -> "
            "ST_ERROR", eRet == ST_ERROR);
    eRet = widget_label_set_text((wid_label_t *)ptRow, "x");
    UC_TEST("[R] (TC-WID-024) widget_label_set_text(row) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [WID]8. STEP: copy the new text (UTF-8 safe truncation) -- */
    /* -- [WID]9. DISPATCH BRANCH: text fits -> copied as is -- */
    /* -- [WID]10. DISPATCH BRANCH: too long -> cut back to a UTF-8
     * char boundary -- */
    /* INTENT[INT-WID-007 → TC-WID-025..028 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a label text is replaced as is when it fits, and truncated to
     * ST_WID_LBL_MAX_STR - 1 bytes otherwise - never in the middle of a
     * UTF-8 multi-byte character (the BUG-16 class: bytes != glyphs) */
    UC_INFO("(INT-WID-007) Label text update and truncation");
    if (ptLbl != NULL)
    {
        UC_CHECK("(INT-WID-007) [Chk] set a short text",
                 widget_label_set_text(ptLbl, "FAT1@1"));
        UC_TEST("[N] (TC-WID-025) short text replaced as is",
                strcmp(ptLbl->szText, "FAT1@1") == 0);

        memset(szLong, 'x', 300);
        szLong[300] = '\0';
        widget_label_set_text(ptLbl, szLong);
        UC_TEST("[R] (TC-WID-026) 300 ASCII chars -> 255 bytes kept",
                strlen(ptLbl->szText) == ST_WID_LBL_MAX_STR - 1);

        /* 300 x U+00E9 'e acute' = 600 bytes C3 A9 C3 A9 ... : byte 255
         * (first left out) is a continuation byte A9, so the cut must
         * move back to 254 bytes = 127 complete characters */
        for (i = 0; i < 300; i++)
        {
            szLong[2 * i]     = (char)0xC3;
            szLong[2 * i + 1] = (char)0xA9;
        }
        szLong[600] = '\0';
        widget_label_set_text(ptLbl, szLong);
        uiLen = strlen(ptLbl->szText);
        UC_TEST("[R] (TC-WID-027) 300 two-byte chars -> cut at 254 bytes, "
                "last character complete",
                uiLen == 254
                && (unsigned char)ptLbl->szText[252] == 0xC3
                && (unsigned char)ptLbl->szText[253] == 0xA9);

        widget_destroy(WID_BASE(ptLbl), NULL);
        ptLbl = NULL;
        eRet = widget_label_create(szLong, NULL, WID_SIZE_FIT, &tRect,
                                   &ptLbl);
        UC_TEST("[R] (TC-WID-028) creation with the same text truncates "
                "identically",
                eRet == ST_NO_ERROR && ptLbl != NULL
                && strlen(ptLbl->szText) == 254);
    } else printf("  [SKIP] (TC-WID-025...028) label not created\n\n");

    if (ptLbl  != NULL) widget_destroy(WID_BASE(ptLbl),  NULL);
    if (ptLbl2 != NULL) widget_destroy(WID_BASE(ptLbl2), NULL);
    if (ptRow  != NULL) widget_destroy(WID_BASE(ptRow),  NULL);
    if (ptRoot != NULL) widget_destroy(WID_BASE(ptRoot), NULL);
}

/*
 * uc03_test_wid_tree() - add_child robustness and ordering, subtree
 *                        destruction and released count
 *
 * Code Coverage:
 *   widgets.c:
 *   -- [WID]12. GUARD: reject NULL or non-widget pointers --
 *   -- [WID]13. GUARD: parent must be a container (root or row) --
 *   -- [WID]14. GUARD: child must be detached, not a root, not an
 *      ancestor of parent --
 *   -- [WID]15. STEP: append child at the end of the children list --
 *   -- [WID]16. GUARD: reject NULL or non-widget pointer --
 *   -- [WID]17. STEP: unlink the widget from its parent's children
 *      list --
 *   -- [WID]18. STEP: release the subtree, report the released
 *      count --
 *   -- [WID]19. STEP: release children first, then the widget itself
 *      (mem_free) --
 *   -- [WID]42. RESULT: pointer is a registered root, row or label --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc03_test_wid_tree(void)
{
    wid_root_t        *ptRoot = NULL;
    wid_row_t         *ptRowA = NULL;
    wid_row_t         *ptRowB = NULL;
    wid_label_t       *ptL1   = NULL;
    wid_label_t       *ptL2   = NULL;
    wid_root_t        *ptRoot2 = NULL;
    renderer_rect_t    tRect  = RENDERER_RECT(0, 0, 200, 100);
    st_obj_generic_t  *ptFake;
    st_error_t         eRet;
    st_u32_t           uiCount;

    printf("\n--- Test group 4b: widget tree (no window) ---\n");

    widget_root_create(&tRect, &ptRoot);
    widget_root_create(&tRect, &ptRoot2);
    widget_row_create(NULL, WID_SIZE_FIT, &tRect, 0.0f, &ptRowA);
    widget_row_create(NULL, WID_SIZE_FIT, &tRect, 0.0f, &ptRowB);
    widget_label_create("L1", NULL, WID_SIZE_FIXED, &tRect, &ptL1);
    widget_label_create("L2", NULL, WID_SIZE_FIXED, &tRect, &ptL2);
    if (ptRoot == NULL || ptRoot2 == NULL || ptRowA == NULL
    ||  ptRowB == NULL || ptL1 == NULL || ptL2 == NULL)
    {
        printf("  [SKIP] (TC-WID-029...047) widget creation failed\n\n");
        return;
    }

    /* Heap object with a valid 64-bit address but no widget magic */
    ptFake = (st_obj_generic_t *)calloc(1, sizeof(wid_label_t));

    /* -- [WID]12. GUARD: reject NULL or non-widget pointers -- */
    /* -- [WID]42. RESULT: pointer is a registered root, row or
     * label -- */
    /* INTENT[INT-WID-008 → TC-WID-029..032 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_add_child() rejects a NULL parent or child and any pointer
     * that is not a registered widget (no magic) */
    UC_INFO("(INT-WID-008) add_child - NULL and non-widget pointers");
    eRet = widget_add_child(NULL, WID_BASE(ptL1));
    UC_TEST("[R] (TC-WID-029) widget_add_child(NULL parent) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_add_child(WID_BASE(ptRoot), NULL);
    UC_TEST("[R] (TC-WID-030) widget_add_child(NULL child) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_add_child((wid_widget_t *)ptFake, WID_BASE(ptL1));
    UC_TEST("[R] (TC-WID-031) widget_add_child(non-widget parent) -> "
            "ST_ERROR", ptFake != NULL && eRet == ST_ERROR);
    eRet = widget_add_child(WID_BASE(ptRoot), (wid_widget_t *)ptFake);
    UC_TEST("[R] (TC-WID-032) widget_add_child(non-widget child) -> "
            "ST_ERROR", ptFake != NULL && eRet == ST_ERROR);

    /* -- [WID]13. GUARD: parent must be a container (root or row) -- */
    /* INTENT[INT-WID-009 → TC-WID-033 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a label cannot hold children */
    UC_INFO("(INT-WID-009) add_child - non-container parent");
    eRet = widget_add_child(WID_BASE(ptL1), WID_BASE(ptL2));
    UC_TEST("[R] (TC-WID-033) widget_add_child(label parent) -> ST_ERROR",
            eRet == ST_ERROR && WID_BASE(ptL2)->ptParent == NULL);

    /* -- [WID]15. STEP: append child at the end of the children
     * list -- */
    /* INTENT[INT-WID-010 → TC-WID-034..036 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * children are appended in insertion order (= draw order) and point
     * back to their parent */
    UC_INFO("(INT-WID-010) add_child - insertion order");
    UC_CHECK("(INT-WID-010) [Chk] root <- rowA",
             widget_add_child(WID_BASE(ptRoot), WID_BASE(ptRowA)));
    UC_CHECK("(INT-WID-010) [Chk] rowA <- rowB",
             widget_add_child(WID_BASE(ptRowA), WID_BASE(ptRowB)));
    UC_CHECK("(INT-WID-010) [Chk] root <- L1",
             widget_add_child(WID_BASE(ptRoot), WID_BASE(ptL1)));
    UC_CHECK("(INT-WID-010) [Chk] root <- L2",
             widget_add_child(WID_BASE(ptRoot), WID_BASE(ptL2)));
    UC_TEST("[N] (TC-WID-034) root children are rowA, L1, L2 in order",
            WID_BASE(ptRoot)->ptFirstChild == WID_BASE(ptRowA)
            && WID_BASE(ptRowA)->ptNextSibling == WID_BASE(ptL1)
            && WID_BASE(ptL1)->ptNextSibling == WID_BASE(ptL2)
            && WID_BASE(ptL2)->ptNextSibling == NULL);
    UC_TEST("[N] (TC-WID-035) children point back to their parent",
            WID_BASE(ptRowA)->ptParent == WID_BASE(ptRoot)
            && WID_BASE(ptRowB)->ptParent == WID_BASE(ptRowA)
            && WID_BASE(ptL2)->ptParent == WID_BASE(ptRoot));
    UC_TEST("[N] (TC-WID-036) rowB is rowA's only child",
            WID_BASE(ptRowA)->ptFirstChild == WID_BASE(ptRowB)
            && WID_BASE(ptRowB)->ptNextSibling == NULL);

    /* -- [WID]14. GUARD: child must be detached, not a root, not an
     * ancestor of parent -- */
    /* INTENT[INT-WID-011 → TC-WID-037..040 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a root cannot become a child, a widget cannot have two parents,
     * and no cycle can be built (self-parenting or attaching an
     * ancestor under its own descendant) */
    UC_INFO("(INT-WID-011) add_child - root, attached child, cycles");
    eRet = widget_add_child(WID_BASE(ptRoot), WID_BASE(ptRoot2));
    UC_TEST("[R] (TC-WID-037) widget_add_child(root child) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_add_child(WID_BASE(ptRoot), WID_BASE(ptRowB));
    UC_TEST("[R] (TC-WID-038) widget_add_child(already attached) -> "
            "ST_ERROR", eRet == ST_ERROR
            && WID_BASE(ptRowB)->ptParent == WID_BASE(ptRowA));
    eRet = widget_add_child(WID_BASE(ptRowB), WID_BASE(ptRowB));
    UC_TEST("[R] (TC-WID-039) widget_add_child(child == parent) -> "
            "ST_ERROR", eRet == ST_ERROR);
    /* Detach rowA from the root first so that only the ancestor rule
     * can reject it (not the "already attached" one) */
    WID_BASE(ptRoot)->ptFirstChild = WID_BASE(ptL1);
    WID_BASE(ptRowA)->ptParent     = NULL;
    WID_BASE(ptRowA)->ptNextSibling = NULL;
    eRet = widget_add_child(WID_BASE(ptRowB), WID_BASE(ptRowA));
    UC_TEST("[R] (TC-WID-040) widget_add_child(ancestor under its "
            "descendant) -> ST_ERROR", eRet == ST_ERROR);
    /* Restore: rowA back as the root's first child */
    WID_BASE(ptRowA)->ptParent      = WID_BASE(ptRoot);
    WID_BASE(ptRowA)->ptNextSibling = WID_BASE(ptL1);
    WID_BASE(ptRoot)->ptFirstChild  = WID_BASE(ptRowA);

    /* -- [WID]16. GUARD: reject NULL or non-widget pointer -- */
    /* -- [WID]42. RESULT: pointer is a registered root, row or
     * label -- */
    /* INTENT[INT-WID-012 → TC-WID-041..042 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_destroy() rejects NULL and non-widget pointers */
    UC_INFO("(INT-WID-012) destroy - invalid pointers");
    eRet = widget_destroy(NULL, &uiCount);
    UC_TEST("[R] (TC-WID-041) widget_destroy(NULL) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_destroy((wid_widget_t *)ptFake, &uiCount);
    UC_TEST("[R] (TC-WID-042) widget_destroy(non-widget) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [WID]17. STEP: unlink the widget from its parent's children
     * list -- */
    /* -- [WID]18. STEP: release the subtree, report the released
     * count -- */
    /* -- [WID]19. STEP: release children first, then the widget itself
     * (mem_free) -- */
    /* INTENT[INT-WID-013 → TC-WID-043..048 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * destroying a widget unlinks it from its parent (its siblings are
     * relinked) and releases its whole subtree, reporting how many
     * widgets were released; the count pointer is optional */
    UC_INFO("(INT-WID-013) destroy - unlink and subtree release");
    uiCount = 0u;
    eRet = widget_destroy(WID_BASE(ptL1), &uiCount);
    ptL1 = NULL;
    UC_TEST("[N] (TC-WID-043) destroying middle child L1 releases 1 widget",
            eRet == ST_NO_ERROR && uiCount == 1u);
    UC_TEST("[N] (TC-WID-044) its siblings are relinked (rowA -> L2)",
            WID_BASE(ptRowA)->ptNextSibling == WID_BASE(ptL2));
    uiCount = 0u;
    eRet = widget_destroy(WID_BASE(ptRowA), &uiCount);
    ptRowA = NULL;
    ptRowB = NULL;
    UC_TEST("[N] (TC-WID-045) destroying rowA releases rowA + rowB",
            eRet == ST_NO_ERROR && uiCount == 2u);
    UC_TEST("[N] (TC-WID-046) root's first child is now L2",
            WID_BASE(ptRoot)->ptFirstChild == WID_BASE(ptL2));
    uiCount = 0u;
    eRet = widget_destroy(WID_BASE(ptRoot), &uiCount);
    ptRoot = NULL;
    ptL2   = NULL;
    UC_TEST("[N] (TC-WID-047) destroying the root releases root + L2",
            eRet == ST_NO_ERROR && uiCount == 2u);

    eRet = widget_destroy(WID_BASE(ptRoot2), NULL);
    UC_TEST("[N] (TC-WID-048) widget_destroy() accepts a NULL count",
            eRet == ST_NO_ERROR);
    free(ptFake);
}

/*
 * uc03_test_wid_layout() - layout, clipping, hidden widgets, hit-test
 *                          and paint guards with FIXED-size widgets and
 *                          a fake renderer (no window)
 *
 * Code Coverage:
 *   widgets.c:
 *   -- [WID]20. GUARD: reject NULL params or non-widget pointer --
 *   -- [WID]21. STEP: measure pass (bottom-up), stop on first measure
 *      error --
 *   -- [WID]22. STEP: arrange pass, clipped by parent's visible box or
 *      own box --
 *   -- [WID]23. DISPATCH BRANCH: hidden widget -> subtree not
 *      measured --
 *   -- [WID]24. STEP: measure children first, then self if
 *      WID_SIZE_FIT --
 *   -- [WID]25. STEP: set position, tVisible = tRect clipped, then
 *      arrange children --
 *   -- [WID]26. DISPATCH BRANCH: no overlap -> empty box (zero
 *      width/height) --
 *   -- [WID]27. STEP: each child keeps its own position, clipped by
 *      the root --
 *   -- [WID]28. DISPATCH BRANCH: hidden child -> empty visible box,
 *      takes no room --
 *   -- [WID]29. STEP: place child after the previous one + spacing,
 *      inside the padding --
 *   -- [WID]30. STEP: width = sum of visible children + spacings,
 *      height = tallest --
 *   -- [WID]31. GUARD: text measure failure -> ST_ERROR --
 *   -- [WID]33. GUARD: reject NULL params or non-widget pointer --
 *   -- [WID]39. GUARD: reject NULL params or non-widget pointer --
 *   -- [WID]40. DISPATCH BRANCH: hidden or point outside tVisible ->
 *      no hit --
 *   -- [WID]41. RESULT: last child hit wins (drawn on top), else the
 *      widget itself --
 *   -- [WID]43. RESULT: padding plus border width (negative -> 0) --
 *
 *   renderer.c:
 *   -- [RND]25. Call platform-specific text measure function --
 *
 *   win_D2D.c:
 *   -- [D2D]27. NULL platform-specific context is rejected --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc03_test_wid_layout(void)
{
    wid_root_t       *ptRoot = NULL;
    wid_row_t        *ptRow  = NULL;
    wid_label_t      *aptL[3] = { NULL, NULL, NULL };
    wid_label_t      *ptEdge = NULL;
    wid_label_t      *ptOut  = NULL;
    wid_label_t      *ptOv1  = NULL;
    wid_label_t      *ptOv2  = NULL;
    wid_label_t      *ptFit  = NULL;
    wid_widget_t     *ptHit  = NULL;
    wid_widget_t     *ptW;
    renderer_t        hFake  = (renderer_t)&g_uc03_tFakeR;
    renderer_rect_t   tRoot  = RENDERER_RECT(0, 0, 200, 100);
    renderer_rect_t   tRowR  = RENDERER_RECT(10, 10, 0, 0);
    renderer_rect_t   tL1    = RENDERER_RECT(0, 0, 30, 10);
    renderer_rect_t   tL2    = RENDERER_RECT(0, 0, 40, 10);
    renderer_rect_t   tL3    = RENDERER_RECT(0, 0, 20, 10);
    renderer_rect_t   tEdge  = RENDERER_RECT(190, 90, 30, 30);
    renderer_rect_t   tOut   = RENDERER_RECT(300, 10, 20, 10);
    renderer_rect_t   tOv1   = RENDERER_RECT(100, 50, 20, 20);
    renderer_rect_t   tOv2   = RENDERER_RECT(105, 55, 20, 20);
    renderer_color_t  tGray  = RENDERER_COLOR_GRAY;
    wid_style_t       tRowS;
    st_error_t        eRet;

    printf("\n--- Test group 4c: widget layout / hit-test (no window) ---\n");

    memset(&g_uc03_tFakeR, 0, sizeof(g_uc03_tFakeR));
    /* Row: border 1 + padding 2 -> inset 3; spacing 5 */
    tRowS = uc03_wid_style(tGray, tGray, 1.0f, 2.0f);
    widget_root_create(&tRoot, &ptRoot);
    widget_row_create(&tRowS, WID_SIZE_FIT, &tRowR, 5.0f, &ptRow);
    widget_label_create("L1", NULL, WID_SIZE_FIXED, &tL1, &aptL[0]);
    widget_label_create("L2", NULL, WID_SIZE_FIXED, &tL2, &aptL[1]);
    widget_label_create("L3", NULL, WID_SIZE_FIXED, &tL3, &aptL[2]);
    widget_label_create("EDGE", NULL, WID_SIZE_FIXED, &tEdge, &ptEdge);
    widget_label_create("OUT", NULL, WID_SIZE_FIXED, &tOut, &ptOut);
    widget_label_create("OV1", NULL, WID_SIZE_FIXED, &tOv1, &ptOv1);
    widget_label_create("OV2", NULL, WID_SIZE_FIXED, &tOv2, &ptOv2);
    if (ptRoot == NULL || ptRow == NULL || aptL[0] == NULL
    ||  aptL[1] == NULL || aptL[2] == NULL || ptEdge == NULL
    ||  ptOut == NULL || ptOv1 == NULL || ptOv2 == NULL)
    {
        printf("  [SKIP] (TC-WID-049...075) widget creation failed\n\n");
        return;
    }
    widget_add_child(WID_BASE(ptRoot), WID_BASE(ptRow));
    widget_add_child(WID_BASE(ptRow),  WID_BASE(aptL[0]));
    widget_add_child(WID_BASE(ptRow),  WID_BASE(aptL[1]));
    widget_add_child(WID_BASE(ptRow),  WID_BASE(aptL[2]));
    widget_add_child(WID_BASE(ptRoot), WID_BASE(ptEdge));
    widget_add_child(WID_BASE(ptRoot), WID_BASE(ptOut));
    widget_add_child(WID_BASE(ptRoot), WID_BASE(ptOv1));
    widget_add_child(WID_BASE(ptRoot), WID_BASE(ptOv2));

    /* -- [WID]20. GUARD: reject NULL params or non-widget pointer -- */
    /* INTENT[INT-WID-014 → TC-WID-049..051 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_layout() rejects a NULL widget, a NULL renderer and a
     * pointer that is not a widget */
    UC_INFO("(INT-WID-014) layout - invalid parameters");
    eRet = widget_layout(NULL, hFake);
    UC_TEST("[R] (TC-WID-049) widget_layout(NULL widget) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_layout(WID_BASE(ptRoot), NULL);
    UC_TEST("[R] (TC-WID-050) widget_layout(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_layout((wid_widget_t *)hFake, hFake);
    UC_TEST("[R] (TC-WID-051) widget_layout(non-widget) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [WID]21. STEP: measure pass (bottom-up), stop on first measure
     * error -- */
    /* -- [WID]22. STEP: arrange pass, clipped by parent's visible box
     * or own box -- */
    /* -- [WID]24. STEP: measure children first, then self if
     * WID_SIZE_FIT -- */
    /* -- [WID]25. STEP: set position, tVisible = tRect clipped, then
     * arrange children -- */
    /* -- [WID]27. STEP: each child keeps its own position, clipped by
     * the root -- */
    /* -- [WID]29. STEP: place child after the previous one + spacing,
     * inside the padding -- */
    /* -- [WID]30. STEP: width = sum of visible children + spacings,
     * height = tallest -- */
    /* -- [WID]43. RESULT: padding plus border width (negative ->
     * 0) -- */
    /* INTENT[INT-WID-015 → TC-WID-052..057 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a FIT row is sized from its FIXED children (no text to measure,
     * so no real renderer needed) and places them one after the other,
     * spacing apart, inside its inset (padding + border): children
     * never overlap and stay fully visible inside the root */
    UC_INFO("(INT-WID-015) layout - FIT row of FIXED labels");
    UC_CHECK("(INT-WID-015) [Chk] widget_layout(root)",
             widget_layout(WID_BASE(ptRoot), hFake));
    ptW = WID_BASE(ptRow);
    UC_TEST("[N] (TC-WID-052) row size = 30+40+20 + 2x5 + 2x3 = 106 x 16",
            ptW->tRect.fW == 106.0f && ptW->tRect.fH == 16.0f);
    UC_TEST("[N] (TC-WID-053) row keeps its position (10,10)",
            ptW->tRect.fX == 10.0f && ptW->tRect.fY == 10.0f);
    UC_TEST("[N] (TC-WID-054) L1 at (13,13), inside the inset",
            WID_BASE(aptL[0])->tRect.fX == 13.0f
            && WID_BASE(aptL[0])->tRect.fY == 13.0f);
    UC_TEST("[N] (TC-WID-055) L2 at 13+30+5 = 48 (no overlap)",
            WID_BASE(aptL[1])->tRect.fX == 48.0f);
    UC_TEST("[N] (TC-WID-056) L3 at 48+40+5 = 93 (no overlap)",
            WID_BASE(aptL[2])->tRect.fX == 93.0f);
    UC_TEST("[N] (TC-WID-057) children fully visible (tVisible == tRect)",
            WID_BASE(aptL[2])->tVisible.fX == 93.0f
            && WID_BASE(aptL[2])->tVisible.fW == 20.0f
            && WID_BASE(aptL[2])->tVisible.fH == 10.0f);

    /* -- [WID]26. DISPATCH BRANCH: no overlap -> empty box (zero
     * width/height) -- */
    /* INTENT[INT-WID-016 → TC-WID-058..059 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a widget crossing the root (window) edge is clipped at that edge;
     * a widget entirely outside gets an empty visible box */
    UC_INFO("(INT-WID-016) layout - clipping at the root edge");
    ptW = WID_BASE(ptEdge);
    UC_TEST("[N] (TC-WID-058) EDGE (190,90,30,30) visible (190,90,10,10)",
            ptW->tVisible.fX == 190.0f && ptW->tVisible.fY == 90.0f
            && ptW->tVisible.fW == 10.0f && ptW->tVisible.fH == 10.0f);
    ptW = WID_BASE(ptOut);
    UC_TEST("[N] (TC-WID-059) OUT (300,10) entirely outside -> empty",
            ptW->tVisible.fW == 0.0f && ptW->tVisible.fH == 0.0f);

    /* -- [WID]28. DISPATCH BRANCH: hidden child -> empty visible box,
     * takes no room -- */
    /* -- [WID]23. DISPATCH BRANCH: hidden widget -> subtree not
     * measured -- */
    /* INTENT[INT-WID-017 → TC-WID-060..062 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a hidden child takes no room in its row: the next child moves to
     * its place and the row shrinks */
    UC_INFO("(INT-WID-017) layout - hidden child in a row");
    WID_BASE(aptL[1])->bVisible = ST_FALSE;
    widget_layout(WID_BASE(ptRoot), hFake);
    UC_TEST("[N] (TC-WID-060) L3 moves to 13+30+5 = 48",
            WID_BASE(aptL[2])->tRect.fX == 48.0f);
    UC_TEST("[N] (TC-WID-061) row shrinks to 30+20+5+6 = 61",
            WID_BASE(ptRow)->tRect.fW == 61.0f);
    UC_TEST("[N] (TC-WID-062) hidden L2 has an empty visible box",
            WID_BASE(aptL[1])->tVisible.fW == 0.0f);
    WID_BASE(aptL[1])->bVisible = ST_TRUE;
    widget_layout(WID_BASE(ptRoot), hFake);

    /* -- [WID]39. GUARD: reject NULL params or non-widget pointer -- */
    /* INTENT[INT-WID-018 → TC-WID-063..064 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_hit_test() rejects a NULL widget and a NULL output */
    UC_INFO("(INT-WID-018) hit-test - invalid parameters");
    eRet = widget_hit_test(NULL, 1.0f, 1.0f, &ptHit);
    UC_TEST("[R] (TC-WID-063) widget_hit_test(NULL widget) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_hit_test(WID_BASE(ptRoot), 1.0f, 1.0f, NULL);
    UC_TEST("[R] (TC-WID-064) widget_hit_test(NULL pptHit) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [WID]40. DISPATCH BRANCH: hidden or point outside tVisible ->
     * no hit -- */
    /* -- [WID]41. RESULT: last child hit wins (drawn on top), else the
     * widget itself -- */
    /* INTENT[INT-WID-019 → TC-WID-065..070 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * the hit-test returns the deepest visible widget under the point:
     * a label inside a row, the row itself in its padding, the root in
     * an empty area, NULL outside the root; among overlapping siblings
     * the last one (drawn on top) wins, and a hidden one is skipped */
    UC_INFO("(INT-WID-019) hit-test - deepest visible widget");
    widget_hit_test(WID_BASE(ptRoot), 60.0f, 15.0f, &ptHit);
    UC_TEST("[N] (TC-WID-065) (60,15) hits L2", ptHit == WID_BASE(aptL[1]));
    widget_hit_test(WID_BASE(ptRoot), 11.0f, 11.0f, &ptHit);
    UC_TEST("[N] (TC-WID-066) (11,11) in the row inset hits the row",
            ptHit == WID_BASE(ptRow));
    widget_hit_test(WID_BASE(ptRoot), 150.0f, 30.0f, &ptHit);
    UC_TEST("[N] (TC-WID-067) (150,30) empty area hits the root",
            ptHit == WID_BASE(ptRoot));
    widget_hit_test(WID_BASE(ptRoot), 250.0f, 50.0f, &ptHit);
    UC_TEST("[N] (TC-WID-068) (250,50) outside the root -> NULL",
            ptHit == NULL);
    widget_hit_test(WID_BASE(ptRoot), 110.0f, 60.0f, &ptHit);
    UC_TEST("[N] (TC-WID-069) overlap (110,60): last sibling OV2 wins",
            ptHit == WID_BASE(ptOv2));
    WID_BASE(ptOv2)->bVisible = ST_FALSE;
    widget_hit_test(WID_BASE(ptRoot), 110.0f, 60.0f, &ptHit);
    UC_TEST("[N] (TC-WID-070) OV2 hidden -> OV1 is hit",
            ptHit == WID_BASE(ptOv1));
    WID_BASE(ptOv2)->bVisible = ST_TRUE;

    /* -- [WID]24. STEP: measure children first, then self if
     * WID_SIZE_FIT -- */
    /* -- [WID]31. GUARD: text measure failure -> ST_ERROR -- */
    /* -- [RND]25. Call platform-specific text measure function -- */
    /* -- [D2D]27. NULL platform-specific context is rejected -- */
    /* INTENT[INT-WID-020 → TC-WID-071..072 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a FIT label needs a real renderer to measure its text: with the
     * fake one (no platform context) the layout stops with ST_ERROR */
    UC_INFO("(INT-WID-020) layout - text measure failure");
    widget_label_create("FIT", NULL, WID_SIZE_FIT, &tL1, &ptFit);
    widget_add_child(WID_BASE(ptRoot), WID_BASE(ptFit));
    eRet = widget_layout(WID_BASE(ptRoot), hFake);
    UC_TEST("[R] (TC-WID-071) layout with a FIT label and no platform -> "
            "ST_ERROR", eRet == ST_ERROR);
    UC_TEST("[R] (TC-WID-072) Trace log last [ERR] is the label measure",
            uc03_check_last_log_entry("[ERR ]", "label text measure failed"));
    widget_destroy(WID_BASE(ptFit), NULL);

    /* -- [WID]33. GUARD: reject NULL params or non-widget pointer -- */
    /* INTENT[INT-WID-021 → TC-WID-073..075 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * widget_paint() rejects a NULL widget, a NULL renderer and a
     * pointer that is not a widget */
    UC_INFO("(INT-WID-021) paint - invalid parameters");
    eRet = widget_paint(NULL, hFake);
    UC_TEST("[R] (TC-WID-073) widget_paint(NULL widget) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_paint(WID_BASE(ptRoot), NULL);
    UC_TEST("[R] (TC-WID-074) widget_paint(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = widget_paint((wid_widget_t *)hFake, hFake);
    UC_TEST("[R] (TC-WID-075) widget_paint(non-widget) -> ST_ERROR",
            eRet == ST_ERROR);

    widget_destroy(WID_BASE(ptRoot), NULL);
}

/* ------------------------------------------------------------------
 * Group 5: widgets sandbox in a real window + D2D spies (UC34.1)
 *
 * Scenes are built by the window's paint callback (window thread, as
 * required by the threading rule of widgets.h) when the test thread
 * asks for a new one, then inspected by the test thread.
 * ------------------------------------------------------------------ */

#define UC03_SCENE_LABEL   1    /* one FIT label, background + border   */
#define UC03_SCENE_ROW     2    /* FIT row of 3 FIT labels, UTF-8 text  */
#define UC03_SCENE_CLIP    3    /* FIXED row overflow + window edge     */
#define UC03_SCENE_HIDDEN  4    /* FIT row, middle label hidden         */

static renderer_t        g_uc03_hWidR   = NULL;
static volatile int      g_uc03_iScene  = 0;    /* asked by test thread */
static volatile int      g_uc03_iBuilt  = 0;    /* built by wnd thread  */
static volatile int      g_uc03_iDrawOK = 0;    /* last gui_draw_widgets*/
static wid_widget_t     *g_uc03_ptScene = NULL; /* scene top widget     */
static wid_widget_t     *g_uc03_ptEdge  = NULL; /* scene 3 edge label   */
static wid_widget_t     *g_uc03_aptW[4];        /* widgets to inspect   */

/* Build the requested scene under the window root (window thread) */
static void uc03_wid_build_scene(gui_window_t hWnd, int iScene)
{
    wid_widget_t     *ptRoot = NULL;
    wid_row_t        *ptRow  = NULL;
    wid_label_t      *ptL    = NULL;
    renderer_rect_t   tAt    = RENDERER_RECT(20, 20, 0, 0);
    renderer_rect_t   tFixed = RENDERER_RECT(20, 20, 100, 30);
    renderer_color_t  tBlue  = RENDERER_COLOR_BLUE;
    renderer_color_t  tYel   = RENDERER_COLOR_YELLOW;
    renderer_color_t  tGray  = RENDERER_COLOR_GRAY;
    wid_style_t       tLblS;
    wid_style_t       tRowS;
    const char       *aszRow[3]   = { "A\xE2\x80\x94" "B", "FAT1@1", "[12]" };
    const char       *aszClip[3]  = { "AAAAAAAA", "BBBBBBBB", "CCCCCCCC" };
    const char       *aszHide[3]  = { "ONE", "TWO", "THREE" };
    const char      **pszTexts;
    int               iW;
    int               iH;
    int               i;

    gui_get_root_widget(hWnd, &ptRoot);
    if (g_uc03_ptScene != NULL)
    {
        widget_destroy(g_uc03_ptScene, NULL);
    }
    if (g_uc03_ptEdge != NULL)
    {
        widget_destroy(g_uc03_ptEdge, NULL);
    }
    g_uc03_ptScene = NULL;
    g_uc03_ptEdge  = NULL;
    memset(g_uc03_aptW, 0, sizeof(g_uc03_aptW));
    if (ptRoot == NULL || iScene == 0)
    {
        return;
    }

    if (iScene == UC03_SCENE_LABEL)
    {
        tLblS = uc03_wid_style(tBlue, tYel, 1.0f, 2.0f);
        widget_label_create("ST4Ever", &tLblS, WID_SIZE_FIT, &tAt, &ptL);
        widget_add_child(ptRoot, WID_BASE(ptL));
        g_uc03_ptScene = WID_BASE(ptL);
        g_uc03_aptW[0] = WID_BASE(ptL);
        return;
    }

    tRowS = uc03_wid_style(tGray, tGray, 0.0f, 4.0f);
    pszTexts = (iScene == UC03_SCENE_ROW)  ? aszRow
             : (iScene == UC03_SCENE_CLIP) ? aszClip : aszHide;
    if (iScene == UC03_SCENE_CLIP)
    {
        widget_row_create(&tRowS, WID_SIZE_FIXED, &tFixed, 8.0f, &ptRow);
    }
    else
    {
        widget_row_create(&tRowS, WID_SIZE_FIT, &tAt, 8.0f, &ptRow);
    }
    widget_add_child(ptRoot, WID_BASE(ptRow));
    g_uc03_ptScene = WID_BASE(ptRow);
    g_uc03_aptW[0] = WID_BASE(ptRow);
    for (i = 0; i < 3; i++)
    {
        ptL = NULL;
        widget_label_create(pszTexts[i], NULL, WID_SIZE_FIT, &tAt, &ptL);
        if (ptL != NULL)
        {
            WID_BASE(ptL)->iId = i + 1;
            widget_add_child(WID_BASE(ptRow), WID_BASE(ptL));
            g_uc03_aptW[i + 1] = WID_BASE(ptL);
        }
    }
    if (iScene == UC03_SCENE_HIDDEN && g_uc03_aptW[2] != NULL)
    {
        g_uc03_aptW[2]->bVisible = ST_FALSE;
    }
    if (iScene == UC03_SCENE_CLIP)
    {
        /* A label crossing the right window edge by its last 30 px */
        gui_get_size(hWnd, &iW, &iH);
        tAt.fX = (float)(iW - 30);
        tAt.fY = 100.0f;
        ptL    = NULL;
        widget_label_create("EDGE-EDGE-EDGE", NULL, WID_SIZE_FIT, &tAt,
                            &ptL);
        widget_add_child(ptRoot, WID_BASE(ptL));
        g_uc03_ptEdge = WID_BASE(ptL);
    }
}

static void uc03_wid_paint_cb(gui_window_t   hWnd,
                              gui_event_t   *ptEvent,
                              void          *pCtx)
{
    renderer_color_t tBg = {0.10f, 0.10f, 0.20f, 1.0f};
    int              iW;
    int              iH;

    (void)pCtx;

    if (ptEvent->eType == GUI_EVT_PAINT || ptEvent->eType == GUI_EVT_RESIZE)
    {
        if (g_uc03_hWidR == NULL)
            renderer_create(hWnd, &g_uc03_hWidR);
        if (g_uc03_hWidR == NULL)
            return;
        if (ptEvent->eType == GUI_EVT_RESIZE)
            renderer_resize(g_uc03_hWidR, ptEvent->uData.tResize.iWidth,
                            ptEvent->uData.tResize.iHeight);

        if (g_uc03_iBuilt != g_uc03_iScene)
        {
            uc03_wid_build_scene(hWnd, g_uc03_iScene);
            g_uc03_iBuilt = g_uc03_iScene;
        }

        gui_get_size(hWnd, &iW, &iH);
        renderer_begin_draw(g_uc03_hWidR, &tBg);
        g_uc03_iDrawOK = (gui_draw_widgets(hWnd, g_uc03_hWidR, iW, iH)
                          == ST_NO_ERROR);
        renderer_end_draw(g_uc03_hWidR);
    }
    else if (ptEvent->eType == GUI_EVT_CLOSE)
    {
        if (g_uc03_hWidR != NULL)
            renderer_destroy(&g_uc03_hWidR);
    }
}

#ifdef ST_PLATFORM_WINDOWS
/* Ask the window thread for a scene, wait until it is drawn */
static int uc03_wid_show_scene(gui_window_t hWnd, win_d2d_ctx_t *ptD2D,
                               int iScene)
{
    int iWait;

    g_uc03_iScene = iScene;
    win_D2D_spy_reset(ptD2D);
    gui_invalidate(hWnd);
    for (iWait = 0; iWait < 50 && g_uc03_iBuilt != iScene; iWait++)
    {
        platform_sleep_ms(20);
    }
    platform_sleep_ms(100);     /* let the frame complete */
    return (g_uc03_iBuilt == iScene && g_uc03_iDrawOK);
}

/* DrawText spy for the first text containing szNeedle, NULL if none */
static const win_D2D_spy_draw_text_t *uc03_wid_find_dt(const char    *szNeedle,
                                                      win_d2d_ctx_t *ptD2D)
{
    int iIdx;

    iIdx = win_D2D_spy_find_text(szNeedle, ptD2D);
    if (iIdx < 0)
    {
        return NULL;
    }
    return (const win_D2D_spy_draw_text_t *)
               win_D2D_get_spy(iIdx, ptD2D, ST_WIN_D2D_SPY_DT);
}

/* DrawText spy whose wide text is exactly wcText (the spy's own
 * win_D2D_spy_find_text() converts its needle with mbstowcs() in the C
 * locale, which cannot express a UTF-8 needle), NULL if none */
static const win_D2D_spy_draw_text_t *uc03_wid_find_dtw(const wchar_t *wcText,
                                                       win_d2d_ctx_t *ptD2D)
{
    const win_D2D_spy_draw_text_t *ptSpy;
    int                            i;

    for (i = (int)ptD2D->uiSpiesCount - 1; i >= 0; i--)
    {
        ptSpy = (const win_D2D_spy_draw_text_t *)
                    win_D2D_get_spy(i, ptD2D, ST_WIN_D2D_SPY_DT);
        if (ptSpy != NULL && wcscmp(ptSpy->wcText, wcText) == 0)
        {
            return ptSpy;
        }
    }
    return NULL;
}
#endif

/*
 * uc03_test_wid_sandbox() - widgets drawn in a real window: root owned
 *                           by the window, text measure, row placement,
 *                           UTF-8, clipping/truncation at a container
 *                           and window edge, hidden child, hit-test,
 *                           release on close - checked with D2D spies
 *
 * Code Coverage:
 *   gui.c:
 *   -- [GUI]13. STEP: create the root widget before the window thread
 *      starts (UC34.1) --
 *   -- [GUI]14. STEP: release the widget tree once the window thread is
 *      joined --
 *   -- [GUI]16. GUARD: reject NULL params or a window without a root
 *      widget --
 *   -- [GUI]17. STEP: resync the root to the client size, then layout
 *      and paint the tree --
 *   -- [GUI]18. GUARD: reject NULL hWnd/pptRoot --
 *   -- [GUI]19. RESULT: expose the window's root widget --
 *
 *   widgets.c:
 *   -- [WID]18. STEP: release the subtree, report the released
 *      count --
 *   -- [WID]19. STEP: release children first, then the widget itself
 *      (mem_free) --
 *   -- [WID]24. STEP: measure children first, then self if
 *      WID_SIZE_FIT --
 *   -- [WID]26. DISPATCH BRANCH: no overlap -> empty box (zero
 *      width/height) --
 *   -- [WID]28. DISPATCH BRANCH: hidden child -> empty visible box,
 *      takes no room --
 *   -- [WID]29. STEP: place child after the previous one + spacing,
 *      inside the padding --
 *   -- [WID]30. STEP: width = sum of visible children + spacings,
 *      height = tallest --
 *   -- [WID]32. STEP: size = text box + padding and border on each
 *      side --
 *   -- [WID]34. DISPATCH BRANCH: hidden or fully clipped -> nothing
 *      drawn, subtree skipped --
 *   -- [WID]35. STEP: draw self, then children in insertion order --
 *   -- [WID]36. DISPATCH BRANCH: opaque background -> fill the visible
 *      box --
 *   -- [WID]37. DISPATCH BRANCH: border width > 0 -> outline the
 *      visible box --
 *   -- [WID]38. DISPATCH BRANCH: inner text box clipped by tVisible,
 *      drawn only if not empty --
 *   -- [WID]40. DISPATCH BRANCH: hidden or point outside tVisible ->
 *      no hit --
 *   -- [WID]41. RESULT: last child hit wins (drawn on top), else the
 *      widget itself --
 *
 *   renderer.c:
 *   -- [RND]25. Call platform-specific text measure function --
 *
 *   win_D2D.c:
 *   -- [D2D]26. NULL parameters are rejected with ST_ERROR --
 *   -- [D2D]28. UTF-8 -> WCHAR conversion failure returns ST_ERROR --
 *   -- [D2D]29. Measure via a DirectWrite text layout (GetMetrics) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc03_test_wid_sandbox(void)
{
#ifdef ST_PLATFORM_WINDOWS
    gui_wnd_desc_t                      tDesc;
    gui_window_t                        hWnd   = NULL;
    struct gui_window_s                *ptWnd  = NULL;
    win_d2d_ctx_t                      *ptD2D  = NULL;
    wid_widget_t                       *ptRoot = NULL;
    wid_widget_t                       *ptHit  = NULL;
    wid_widget_t                      **apW    = g_uc03_aptW;
    const win_D2D_spy_draw_text_t      *aptDT[3];
    const win_D2D_spy_draw_text_t      *ptDT;
    const win_D2D_spy_fill_rectangle_t *ptFR;
    const win_D2D_spy_draw_rectangle_t *ptDR;
    gui_context_t                      *ptGUICtx;
    st_error_t                          eRet;
    char                               *szHuge;
    float                               fCell;
    float                               fCellH;
    float                               fW;
    float                               fH;
    int                                 iW;
    int                                 iH;
    int                                 iIdx;
    int                                 bOK;

    printf("\n--- Test group 5: widgets sandbox in a real window ---\n");

    ptGUICtx = (gui_context_t *)gui_init();
    ptGUICtx->bActiveSpies = ST_TRUE;   /* latched at gui_open_window() */
    memset(&tDesc, 0, sizeof(tDesc));
    tDesc.szTitle  = "ST4Ever - UC3 widgets sandbox";
    tDesc.eType    = GUI_WND_DIR;
    tDesc.pfnEvent = uc03_wid_paint_cb;
    tDesc.pUserCtx = NULL;
    g_uc03_iScene  = 0;
    g_uc03_iBuilt  = 0;

    if (gui_open_window(&tDesc, &hWnd) != ST_NO_ERROR || hWnd == NULL)
    {
        printf("  [SKIP] (TC-WID-076...111) sandbox window not opened\n\n");
        return;
    }
    platform_sleep_ms(200);
    ptWnd = (struct gui_window_s *)hWnd;
    if (ptWnd->ptRenderer != NULL)
    {
        ptD2D = (win_d2d_ctx_t *)((renderer_t)ptWnd->ptRenderer)->pPlatform;
    }
    if (ptD2D == NULL)
    {
        printf("  [SKIP] (TC-WID-076...111) no D2D context\n\n");
        gui_close_window(hWnd);
        return;
    }
    fCell  = ptD2D->fMonoCellW;
    fCellH = ptD2D->fMonoCellH;

    /* -- [GUI]13. STEP: create the root widget before the window thread
     * starts (UC34.1) -- */
    /* -- [GUI]18. GUARD: reject NULL hWnd/pptRoot -- */
    /* -- [GUI]19. RESULT: expose the window's root widget -- */
    /* INTENT[INT-WID-022 → TC-WID-076..079 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * an open window always owns a root widget (created before its
     * thread could dispatch the first paint); gui_get_root_widget()
     * exposes it and rejects NULL parameters */
    UC_INFO("(INT-WID-022) Window root widget");
    gIsObject = ST_FALSE;
    if (ptWnd->ptRootWidget != NULL)
    {
        UC_CHECK_OBJ(ptWnd->ptRootWidget, ST_WID_ROOT_T);
    }
    UC_TEST("[N] (TC-WID-076) window owns an ST_WID_ROOT_T root",
            gIsObject == ST_TRUE);
    eRet = gui_get_root_widget(hWnd, &ptRoot);
    UC_TEST("[N] (TC-WID-077) gui_get_root_widget() returns that root",
            eRet == ST_NO_ERROR && ptRoot == ptWnd->ptRootWidget);
    eRet = gui_get_root_widget(NULL, &ptRoot);
    UC_TEST("[R] (TC-WID-078) gui_get_root_widget(NULL hWnd) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = gui_get_root_widget(hWnd, NULL);
    UC_TEST("[R] (TC-WID-079) gui_get_root_widget(NULL pptRoot) -> "
            "ST_ERROR", eRet == ST_ERROR);

    /* -- [GUI]16. GUARD: reject NULL params or a window without a root
     * widget -- */
    /* INTENT[INT-WID-023 → TC-WID-080..082 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * gui_draw_widgets() rejects a NULL window, a NULL renderer and a
     * negative size (all checked before the tree is touched) */
    UC_INFO("(INT-WID-023) gui_draw_widgets() - invalid parameters");
    eRet = gui_draw_widgets(NULL, (void *)&g_dummy, 10, 10);
    UC_TEST("[R] (TC-WID-080) gui_draw_widgets(NULL hWnd) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = gui_draw_widgets(hWnd, NULL, 10, 10);
    UC_TEST("[R] (TC-WID-081) gui_draw_widgets(NULL hCtx) -> ST_ERROR",
            eRet == ST_ERROR);
    eRet = gui_draw_widgets(hWnd, (void *)&g_dummy, -1, 10);
    UC_TEST("[R] (TC-WID-082) gui_draw_widgets(width -1) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [GUI]17. STEP: resync the root to the client size, then layout
     * and paint the tree -- */
    /* -- [WID]24. STEP: measure children first, then self if
     * WID_SIZE_FIT -- */
    /* -- [WID]32. STEP: size = text box + padding and border on each
     * side -- */
    /* -- [WID]35. STEP: draw self, then children in insertion
     * order -- */
    /* -- [WID]36. DISPATCH BRANCH: opaque background -> fill the
     * visible box -- */
    /* -- [WID]37. DISPATCH BRANCH: border width > 0 -> outline the
     * visible box -- */
    /* -- [WID]38. DISPATCH BRANCH: inner text box clipped by tVisible,
     * drawn only if not empty -- */
    /* -- [RND]25. Call platform-specific text measure function -- */
    /* -- [D2D]26. NULL parameters are rejected with ST_ERROR -- */
    /* -- [D2D]29. Measure via a DirectWrite text layout
     * (GetMetrics) -- */
    /* INTENT[INT-WID-024 → TC-WID-083..090 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a FIT label is sized to its measured text (7 mono cells) plus
     * padding 2 and border 1 on each side, the root follows the client
     * size, and the label is drawn as background fill, border outline
     * and text inside the inset - exactly the parameters seen by D2D */
    UC_INFO("(INT-WID-024) Scene 1 - one FIT label");
    bOK = uc03_wid_show_scene(hWnd, ptD2D, UC03_SCENE_LABEL);
    UC_TEST("[N] (TC-WID-083) scene built and gui_draw_widgets() OK", bOK);
    gui_get_size(hWnd, &iW, &iH);
    UC_TEST("[N] (TC-WID-084) root resynced to the client size",
            ptRoot != NULL && ptRoot->tRect.fW == (float)iW
            && ptRoot->tRect.fH == (float)iH);
    if (bOK && apW[0] != NULL)
    {
        UC_TEST("[N] (TC-WID-085) label size = text (7 cells x 1 line) + 6",
                uc03_feq(apW[0]->tRect.fW, 7.0f * fCell + 6.0f)
                && uc03_feq(apW[0]->tRect.fH, fCellH + 6.0f));
        iIdx = win_D2D_spy_find_fill_rect_color(0.20f, 0.40f, 0.95f, 1.0f,
                                                ptD2D);
        ptFR = (iIdx < 0) ? NULL : (const win_D2D_spy_fill_rectangle_t *)
                   win_D2D_get_spy(iIdx, ptD2D, ST_WIN_D2D_SPY_FR);
        UC_TEST("[N] (TC-WID-086) blue background filled on the label box",
                ptFR != NULL && ptFR->tRect.fX == 20.0f
                && ptFR->tRect.fY == 20.0f
                && uc03_feq(ptFR->tRect.fW, apW[0]->tRect.fW));
        ptDR = (const win_D2D_spy_draw_rectangle_t *)
                   win_D2D_get_spy(-1, ptD2D, ST_WIN_D2D_SPY_DR);
        UC_TEST("[N] (TC-WID-087) yellow 1 px border on the label box",
                ptDR != NULL && ptDR->fStroke == 1.0f
                && ptDR->tColor.r == 0.95f && ptDR->tColor.g == 0.90f
                && ptDR->tRect.fX == 20.0f
                && uc03_feq(ptDR->tRect.fW, apW[0]->tRect.fW));
        ptDT = uc03_wid_find_dt("ST4Ever", ptD2D);
        UC_TEST("[N] (TC-WID-088) text drawn inside the inset at (23,23)",
                ptDT != NULL && ptDT->tRect.fX == 23.0f
                && ptDT->tRect.fY == 23.0f);
        UC_TEST("[N] (TC-WID-089) text box width = 7 mono cells",
                ptDT != NULL && uc03_feq(ptDT->tRect.fW, 7.0f * fCell));
        UC_TEST("[N] (TC-WID-090) text drawn white, mono, left-aligned",
                ptDT != NULL && ptDT->tColor.r == 1.0f
                && ptDT->eFontId == RENDERER_FONT_MONO
                && ptDT->eAlign == RENDERER_ALIGN_LEFT);
    } else printf("  [SKIP] (TC-WID-085...090) scene 1 not drawn\n\n");

    /* -- [WID]29. STEP: place child after the previous one + spacing,
     * inside the padding -- */
    /* -- [WID]30. STEP: width = sum of visible children + spacings,
     * height = tallest -- */
    /* INTENT[INT-WID-025 → TC-WID-091..096 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a FIT row of 3 FIT labels (the future edit_hex band pattern)
     * lays them out side by side, 8 px apart inside a 4 px padding:
     * the UTF-8 em dash counts as one glyph (not 3 bytes - BUG-16) and
     * the drawn texts never overlap */
    UC_INFO("(INT-WID-025) Scene 2 - FIT row of FIT labels");
    bOK = uc03_wid_show_scene(hWnd, ptD2D, UC03_SCENE_ROW);
    if (bOK && apW[0] != NULL && apW[1] != NULL && apW[2] != NULL
    &&  apW[3] != NULL)
    {
        UC_TEST("[N] (TC-WID-091) 'A<em dash>B' is 3 cells wide (UTF-8)",
                uc03_feq(apW[1]->tRect.fW, 3.0f * fCell));
        UC_TEST("[N] (TC-WID-092) first label at row.x + padding 4",
                uc03_feq(apW[1]->tRect.fX, apW[0]->tRect.fX + 4.0f));
        UC_TEST("[N] (TC-WID-093) each label starts 8 px after the "
                "previous one",
                uc03_feq(apW[2]->tRect.fX,
                         apW[1]->tRect.fX + apW[1]->tRect.fW + 8.0f)
                && uc03_feq(apW[3]->tRect.fX,
                            apW[2]->tRect.fX + apW[2]->tRect.fW + 8.0f));
        UC_TEST("[N] (TC-WID-094) row size = labels + 2 x 8 + 2 x 4",
                uc03_feq(apW[0]->tRect.fW, apW[1]->tRect.fW
                         + apW[2]->tRect.fW + apW[3]->tRect.fW + 24.0f)
                && uc03_feq(apW[0]->tRect.fH, fCellH + 8.0f));
        aptDT[0] = uc03_wid_find_dtw(L"A\x2014" L"B", ptD2D);
        aptDT[1] = uc03_wid_find_dt("FAT1@1", ptD2D);
        aptDT[2] = uc03_wid_find_dt("[12]", ptD2D);
        UC_TEST("[N] (TC-WID-095) the 3 texts are drawn (em dash received as "
                "one U+2014 WCHAR), none overlapping",
                aptDT[0] != NULL && aptDT[1] != NULL && aptDT[2] != NULL
                && aptDT[0]->tRect.fX + aptDT[0]->tRect.fW
                   <= aptDT[1]->tRect.fX
                && aptDT[1]->tRect.fX + aptDT[1]->tRect.fW
                   <= aptDT[2]->tRect.fX);
        iIdx = win_D2D_spy_find_fill_rect_color(0.25f, 0.25f, 0.25f, 1.0f,
                                                ptD2D);
        ptFR = (iIdx < 0) ? NULL : (const win_D2D_spy_fill_rectangle_t *)
                   win_D2D_get_spy(iIdx, ptD2D, ST_WIN_D2D_SPY_FR);
        UC_TEST("[N] (TC-WID-096) row background filled on the row box",
                ptFR != NULL && uc03_feq(ptFR->tRect.fW, apW[0]->tRect.fW));
    } else printf("  [SKIP] (TC-WID-091...096) scene 2 not drawn\n\n");

    /* -- [WID]40. DISPATCH BRANCH: hidden or point outside tVisible ->
     * no hit -- */
    /* -- [WID]41. RESULT: last child hit wins (drawn on top), else the
     * widget itself -- */
    /* INTENT[INT-WID-026 → TC-WID-097..100 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * on the real layout, the hit-test finds the label under the mouse
     * (what the edit_hex band labels need for P49 navigation) by its
     * iId, the row in its padding, the root elsewhere, NULL outside */
    UC_INFO("(INT-WID-026) Scene 2 - hit-test on the real layout");
    if (bOK && apW[2] != NULL && ptRoot != NULL)
    {
        widget_hit_test(ptRoot, apW[2]->tRect.fX + apW[2]->tRect.fW / 2.0f,
                        apW[2]->tRect.fY + apW[2]->tRect.fH / 2.0f, &ptHit);
        UC_TEST("[N] (TC-WID-097) centre of 'FAT1@1' hits iId 2",
                ptHit == apW[2] && ptHit->iId == 2);
        widget_hit_test(ptRoot, apW[0]->tRect.fX + 1.0f,
                        apW[0]->tRect.fY + 1.0f, &ptHit);
        UC_TEST("[N] (TC-WID-098) row padding hits the row",
                ptHit == apW[0]);
        widget_hit_test(ptRoot, 5.0f, (float)iH - 5.0f, &ptHit);
        UC_TEST("[N] (TC-WID-099) empty area hits the root", ptHit == ptRoot);
        widget_hit_test(ptRoot, (float)iW + 10.0f, 5.0f, &ptHit);
        UC_TEST("[N] (TC-WID-100) beyond the client area -> NULL",
                ptHit == NULL);
    } else printf("  [SKIP] (TC-WID-097...100) scene 2 not drawn\n\n");

    /* -- [WID]26. DISPATCH BRANCH: no overlap -> empty box (zero
     * width/height) -- */
    /* -- [WID]34. DISPATCH BRANCH: hidden or fully clipped -> nothing
     * drawn, subtree skipped -- */
    /* INTENT[INT-WID-027 → TC-WID-101..106 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * overflow of a FIXED row (100 px) is truncated at the row edge: the
     * 2nd label is cut there, the 3rd (entirely outside) is not drawn;
     * a label crossing the window edge is cut at that edge */
    UC_INFO("(INT-WID-027) Scene 3 - truncation at row and window edges");
    bOK = uc03_wid_show_scene(hWnd, ptD2D, UC03_SCENE_CLIP);
    if (bOK && apW[2] != NULL && apW[3] != NULL && g_uc03_ptEdge != NULL)
    {
        UC_TEST("[N] (TC-WID-101) 2nd label visible box ends at the row "
                "edge (120)",
                uc03_feq(apW[2]->tVisible.fX + apW[2]->tVisible.fW, 120.0f)
                && apW[2]->tVisible.fW < apW[2]->tRect.fW);
        UC_TEST("[N] (TC-WID-102) 3rd label entirely outside -> empty box",
                apW[3]->tVisible.fW == 0.0f);
        ptDT = uc03_wid_find_dt("BBBBBBBB", ptD2D);
        UC_TEST("[N] (TC-WID-103) 2nd text drawn, clipped at x <= 120",
                ptDT != NULL
                && ptDT->tRect.fX + ptDT->tRect.fW <= 120.0f + 0.01f);
        UC_TEST("[N] (TC-WID-104) 3rd text not drawn at all",
                win_D2D_spy_find_text("CCCCCCCC", ptD2D) == -1);
        UC_TEST("[N] (TC-WID-105) edge label cut to the last 30 px",
                uc03_feq(g_uc03_ptEdge->tVisible.fW, 30.0f)
                && g_uc03_ptEdge->tRect.fW > 30.0f);
        ptDT = uc03_wid_find_dt("EDGE-EDGE-EDGE", ptD2D);
        UC_TEST("[N] (TC-WID-106) edge text box ends at the window edge",
                ptDT != NULL
                && ptDT->tRect.fX + ptDT->tRect.fW <= (float)iW + 0.01f);
    } else printf("  [SKIP] (TC-WID-101...106) scene 3 not drawn\n\n");

    /* -- [WID]28. DISPATCH BRANCH: hidden child -> empty visible box,
     * takes no room -- */
    /* INTENT[INT-WID-028 → TC-WID-107..109 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a hidden label takes no room in its row and is not drawn */
    UC_INFO("(INT-WID-028) Scene 4 - hidden child");
    bOK = uc03_wid_show_scene(hWnd, ptD2D, UC03_SCENE_HIDDEN);
    if (bOK && apW[0] != NULL && apW[1] != NULL && apW[3] != NULL)
    {
        UC_TEST("[N] (TC-WID-107) 'THREE' follows 'ONE' directly",
                uc03_feq(apW[3]->tRect.fX,
                         apW[1]->tRect.fX + apW[1]->tRect.fW + 8.0f));
        UC_TEST("[N] (TC-WID-108) row size ignores the hidden label",
                uc03_feq(apW[0]->tRect.fW,
                         apW[1]->tRect.fW + apW[3]->tRect.fW + 16.0f));
        UC_TEST("[N] (TC-WID-109) hidden 'TWO' is not drawn",
                win_D2D_spy_find_text("TWO", ptD2D) == -1);
    } else printf("  [SKIP] (TC-WID-107...109) scene 4 not drawn\n\n");

    /* -- [D2D]28. UTF-8 -> WCHAR conversion failure returns
     * ST_ERROR -- */
    /* INTENT[INT-WID-029 → TC-WID-110 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * a text longer than the backend conversion buffer (ST_MAX_MSG) is
     * rejected by renderer_measure_text() (fails before any DirectWrite
     * call, so it is safe from the test thread) */
    UC_INFO("(INT-WID-029) measure_text - text too long for the backend");
    szHuge = (char *)malloc(3000);
    if (szHuge != NULL)
    {
        memset(szHuge, 'W', 2999);
        szHuge[2999] = '\0';
        eRet = renderer_measure_text((renderer_t)ptWnd->ptRenderer, szHuge,
                                     RENDERER_FONT_MONO, &fW, &fH);
        UC_TEST("[R] (TC-WID-110) renderer_measure_text(2999 chars) -> "
                "ST_ERROR", eRet == ST_ERROR);
        free(szHuge);
    } else printf("  [SKIP] (TC-WID-110) malloc failed\n\n");

    /* -- [GUI]14. STEP: release the widget tree once the window thread
     * is joined -- */
    /* -- [WID]18. STEP: release the subtree, report the released
     * count -- */
    /* -- [WID]19. STEP: release children first, then the widget itself
     * (mem_free) -- */
    /* INTENT[INT-WID-030 → TC-WID-111 → REQ-xxx-yyy → UFR-xxx-yyy]:
     * closing the window releases its whole widget tree - scene 4 is
     * root + row + 3 labels = 5 widgets (fixes the W1 leak) */
    UC_INFO("(INT-WID-030) Window close releases the widget tree");
    gui_close_window(hWnd);
    hWnd = NULL;
    g_uc03_ptScene = NULL;
    g_uc03_ptEdge  = NULL;
    memset(g_uc03_aptW, 0, sizeof(g_uc03_aptW));
    UC_TEST("[N] (TC-WID-111) log: window closed (5 widget(s) released)",
            uc03_check_last_log_entry("[INF ]", "(5 widget(s) released)"));
#else
    printf("  [SKIP] (TC-WID-076...111) D2D spies are Windows-only\n\n");
#endif
}

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 *
 * [GUI]15 (gui_shutdown: release the widget tree of every window still
 * open) - only reached from ST4Ever_shutdown() at the very end of
 * main(), after the last assertion: gui_shutdown() then memsets its
 * context, so no test can observe the released trees. Its effect is
 * leak-only (same widget_destroy() call as [GUI]14, which is tested).
 *
 * Allocation failures inside WID tags 2, 4, 6 and GUI tag 13
 * (mem_alloc()/widget_root_create() returning NULL), and the
 * CreateTextLayout()/GetMetrics() failure branches inside D2D tag 29
 * (numbers deliberately not bracketed: those tags are TESTED, a
 * bracketed citation here would be counted as RATIONALE - R25.1),
 * need a fault-injection hook that does not exist - same class as the
 * malloc-failure guards of every other module. They sit inside tested
 * STEP blocks, so they carry no tag of their own.
 * ------------------------------------------------------------------ */

/* ------------------------------------------------------------------
 * main
 * ------------------------------------------------------------------ */

int main(void)
{
    char *args[] = {"UC3"};

    printf("\n");
    printf("================================================================\n");
    printf(" UC3 - Direct2D renderer (win_D2D.c + renderer.c)\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC3) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc03_test_lifecycle_guards();
        uc03_test_draw_guards();
        uc03_test_visual();
        uc03_test_wid_create();
        uc03_test_wid_tree();
        uc03_test_wid_layout();
        uc03_test_wid_sandbox();
    }
    else
    {
        printf("  [SKIP] (UC3) ST_MAIN_CTX Object Check failed\n\n");
    }

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC3 PASSED - 0 failures\n");
    }
    else
    {
        printf(" UC3 FAILED - %d failure(s)\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails > 0) ? 1 : 0;
}
