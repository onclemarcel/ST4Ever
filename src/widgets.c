/*
 * widgets.c - ST4Ever GUI Widgets Library (UC34.1)
 *
 * Available widgets: root, row (horizontal container), label.
 * See widgets.h for the frame pipeline (measure -> arrange -> paint),
 * the threading rule and the coordinate convention.
 */

#include "widgets.h"
#include "trace.h"
#include <string.h>

/* ------------------------------------------------------------------
 * Default style: transparent, no border, near-white mono text
 * ------------------------------------------------------------------ */
static const wid_style_t g_wid_tDefaultStyle =
{
    { 0.00f, 0.00f, 0.00f, 0.00f },     /* tBg          : transparent  */
    { 0.95f, 0.95f, 0.95f, 1.00f },     /* tFg          : near white   */
    { 0.50f, 0.50f, 0.50f, 1.00f },     /* tBorder      : mid grey     */
    0.0f,                                /* fBorderWidth : no border    */
    RENDERER_FONT_MONO,                  /* eFont                       */
    0.0f                                 /* fPadding                    */
};

/* ------------------------------------------------------------------
 * Forward declarations (per-type behaviour)
 * ------------------------------------------------------------------ */
static void       wid_root_arrange (wid_widget_t *ptSelf);
static st_error_t wid_row_measure  (wid_widget_t *ptSelf, renderer_t hCtx);
static void       wid_row_arrange  (wid_widget_t *ptSelf);
static void       wid_box_paint    (wid_widget_t *ptSelf, renderer_t hCtx);
static st_error_t wid_label_measure(wid_widget_t *ptSelf, renderer_t hCtx);
static void       wid_label_paint  (wid_widget_t *ptSelf, renderer_t hCtx);

static const wid_vtable_t g_wid_tRootVTbl  =
    { NULL,              wid_root_arrange, NULL            };
static const wid_vtable_t g_wid_tRowVTbl   =
    { wid_row_measure,   wid_row_arrange,  wid_box_paint   };
static const wid_vtable_t g_wid_tLabelVTbl =
    { wid_label_measure, NULL,             wid_label_paint };

/* ------------------------------------------------------------------
 * Generic helpers
 * ------------------------------------------------------------------ */

/*
 * wid_is_widget() - Tell whether a pointer is a registered widget.
 *
 * Parameters:
 *   pWidget [in] : Pointer to check (may be NULL).
 *
 * Returns:
 *   ST_TRUE if pWidget is a root, row or label object, ST_FALSE
 *   otherwise.
 *
 * This helper is currently called by:
 * - every public function's GUARD ([WID]7, 12, 16, 20, 33, 39) -
 *   tested by their NULL / non-widget robustness scenarios
 */
static st_bool_t wid_is_widget(const void *pWidget)
{
    st_bool_t bRoot;
    st_bool_t bRow;
    st_bool_t bLabel;

    // No LOG_TRACE - R22: pure predicate, called on every public entry

    /* -- [WID]42. RESULT: pointer is a registered root, row or label -- */
    if (pWidget == NULL)
    {
        return ST_FALSE;
    }
    CHECK_OBJ(pWidget, ST_WID_ROOT_T, bRoot);
    CHECK_OBJ(pWidget, ST_WID_ROW_T,  bRow);
    CHECK_OBJ(pWidget, ST_WID_LBL_T,  bLabel);
    return (bRoot || bRow || bLabel) ? ST_TRUE : ST_FALSE;
}

/*
 * wid_inset() - Inner margin of a widget: padding + border width.
 *
 * Parameters:
 *   ptW [in] : Widget whose style is read.
 *
 * Returns:
 *   Inset in pixels on each side (a negative border counts as 0).
 *
 * This helper is currently called by:
 * - wid_row_measure() / wid_row_arrange() ([WID]29, 30)
 * - wid_label_measure() / wid_label_paint() ([WID]32, 38)
 *   tested by every padded/bordered layout scenario
 */
static float wid_inset(const wid_widget_t *ptW)
{
    float fBorder;

    // No LOG_TRACE - R22: arithmetic helper, called per layout pass

    /* -- [WID]43. RESULT: padding plus border width (negative -> 0) -- */
    fBorder = (ptW->tStyle.fBorderWidth > 0.0f)
              ? ptW->tStyle.fBorderWidth : 0.0f;
    return ptW->tStyle.fPadding + fBorder;
}

/*
 * wid_intersect() - Intersection of two boxes.
 *
 * Parameters:
 *   ptA   [in]  : First box.
 *   ptB   [in]  : Second box.
 *   ptOut [out] : Intersection; zero width/height if they don't
 *                 overlap.
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - wid_arrange_tree() ([WID]25) - every widget's tVisible
 * - wid_label_paint()  ([WID]38) - the text box
 *   tested by the container/window-edge clipping scenarios
 */
static void wid_intersect(const renderer_rect_t *ptA,
                          const renderer_rect_t *ptB,
                          renderer_rect_t       *ptOut)
{
    float fX1;
    float fY1;
    float fX2;
    float fY2;

    // No LOG_TRACE - R22: arithmetic helper, called per widget per frame

    fX1 = (ptA->fX > ptB->fX) ? ptA->fX : ptB->fX;
    fY1 = (ptA->fY > ptB->fY) ? ptA->fY : ptB->fY;
    fX2 = (ptA->fX + ptA->fW < ptB->fX + ptB->fW)
          ? ptA->fX + ptA->fW : ptB->fX + ptB->fW;
    fY2 = (ptA->fY + ptA->fH < ptB->fY + ptB->fH)
          ? ptA->fY + ptA->fH : ptB->fY + ptB->fH;

    ptOut->fX = fX1;
    ptOut->fY = fY1;
    ptOut->fW = fX2 - fX1;
    ptOut->fH = fY2 - fY1;

    /* -- [WID]26. DISPATCH BRANCH: no overlap -> empty box (zero
     * width/height) -- */
    if (ptOut->fW <= 0.0f || ptOut->fH <= 0.0f)
    {
        ptOut->fW = 0.0f;
        ptOut->fH = 0.0f;
    }
}

/*
 * wid_copy_text() - Copy a UTF-8 string into a label buffer, cutting
 * it on a character boundary when it is too long.
 *
 * Parameters:
 *   szDst [out] : ST_WID_LBL_MAX_STR-byte buffer.
 *   szSrc [in]  : Source UTF-8 string.
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - widget_label_create()   ([WID]6)
 * - widget_label_set_text() ([WID]8)
 *   tested by the short-text and long multi-byte text scenarios
 */
static void wid_copy_text(char *szDst, const char *szSrc)
{
    size_t uiLen;

    // No LOG_TRACE - R22: copy helper

    uiLen = strlen(szSrc);
    /* -- [WID]9. DISPATCH BRANCH: text fits -> copied as is -- */
    if (uiLen < ST_WID_LBL_MAX_STR)
    {
        memcpy(szDst, szSrc, uiLen + 1u);
        return;
    }

    /* -- [WID]10. DISPATCH BRANCH: too long -> cut back to a UTF-8
     * char boundary -- */
    /* szSrc[uiLen] is the first byte left out: if it is a UTF-8
     * continuation byte (10xxxxxx), the cut falls inside a character -
     * move back to that character's lead byte and leave it out too. */
    uiLen = ST_WID_LBL_MAX_STR - 1u;
    while (uiLen > 0u
    &&     (((unsigned char)szSrc[uiLen]) & 0xC0u) == 0x80u)
    {
        uiLen--;
    }
    memcpy(szDst, szSrc, uiLen);
    szDst[uiLen] = '\0';
}

/*
 * wid_init_base() - Fill the generic part of a freshly allocated
 * widget (magic/type already set by mem_alloc()).
 *
 * Parameters:
 *   ptW       [out] : Widget to initialise.
 *   ptVTbl    [in]  : Per-type behaviour.
 *   ptStyle   [in]  : Style, NULL = default style.
 *   eSizeMode [in]  : Size mode.
 *   ptRect    [in]  : Initial bounds.
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - widget_root_create() / widget_row_create() / widget_label_create()
 *   ([WID]2, 4, 6) - tested by every creation scenario
 */
static void wid_init_base(wid_widget_t          *ptW,
                          const wid_vtable_t    *ptVTbl,
                          const wid_style_t     *ptStyle,
                          wid_size_mode_t        eSizeMode,
                          const renderer_rect_t *ptRect)
{
    // No LOG_TRACE - R22: callers already trace

    /* -- [WID]11. DISPATCH BRANCH: NULL style -> default style, else
     * the caller's style -- */
    ptW->tStyle = (ptStyle != NULL) ? *ptStyle : g_wid_tDefaultStyle;

    ptW->ptVTbl        = ptVTbl;
    ptW->ptParent      = NULL;
    ptW->ptFirstChild  = NULL;
    ptW->ptNextSibling = NULL;
    ptW->tRect         = *ptRect;
    ptW->tVisible      = *ptRect;
    ptW->eSizeMode     = eSizeMode;
    ptW->bVisible      = ST_TRUE;
    ptW->iId           = 0;
    ptW->pUserData     = NULL;
}

/*
 * wid_destroy_tree() - Release a widget and its whole subtree.
 *
 * Parameters:
 *   ptW      [in]     : Subtree root (already unlinked by the caller).
 *   puiCount [in/out] : Incremented once per released widget.
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - widget_destroy() ([WID]18) - tested by the subtree release scenario
 *   (released count) and by every window close (gui_close_window())
 */
static void wid_destroy_tree(wid_widget_t *ptW, st_u32_t *puiCount)
{
    wid_widget_t *ptChild;
    wid_widget_t *ptNext;

    // No LOG_TRACE - R22: recursive helper, widget_destroy() traces

    /* -- [WID]19. STEP: release children first, then the widget
     * itself (mem_free) -- */
    ptChild = ptW->ptFirstChild;
    while (ptChild != NULL)
    {
        ptNext = ptChild->ptNextSibling;
        wid_destroy_tree(ptChild, puiCount);
        ptChild = ptNext;
    }
    mem_free(ptW, NULL);
    *puiCount = *puiCount + 1u;
}

/*
 * wid_measure_tree() - Measure pass: children first, then the widget
 * itself if it is WID_SIZE_FIT.
 *
 * Parameters:
 *   ptW  [in/out] : Subtree root.
 *   hCtx [in]     : Renderer used to measure text.
 *
 * Returns:
 *   ST_NO_ERROR on success, ST_ERROR on the first measure failure.
 *
 * This helper is currently called by:
 * - widget_layout() ([WID]21) - tested by every layout scenario
 */
static st_error_t wid_measure_tree(wid_widget_t *ptW, renderer_t hCtx)
{
    wid_widget_t *ptChild;

    // No LOG_TRACE - R22: recursive, called per widget per frame

    /* -- [WID]23. DISPATCH BRANCH: hidden widget -> subtree not
     * measured -- */
    if (ptW->bVisible == ST_FALSE)
    {
        return ST_NO_ERROR;
    }

    /* -- [WID]24. STEP: measure children first, then self if
     * WID_SIZE_FIT -- */
    for (ptChild = ptW->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        if (wid_measure_tree(ptChild, hCtx) != ST_NO_ERROR)
        {
            return ST_ERROR;
        }
    }

    if (ptW->eSizeMode == WID_SIZE_FIT && ptW->ptVTbl->pfnMeasure != NULL)
    {
        return ptW->ptVTbl->pfnMeasure(ptW, hCtx);
    }
    return ST_NO_ERROR;
}

/*
 * wid_arrange_tree() - Arrange pass: position the widget, clip it by
 * ptClip, then let a container place its children.
 *
 * Parameters:
 *   ptW    [in/out] : Widget to place.
 *   fX, fY [in]     : New top-left corner.
 *   ptClip [in]     : Visible box of the parent.
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - widget_layout()    ([WID]22) - the subtree root
 * - wid_root_arrange() ([WID]27) / wid_row_arrange() ([WID]29) -
 *   their children; tested by every layout scenario
 */
static void wid_arrange_tree(wid_widget_t          *ptW,
                             float                  fX,
                             float                  fY,
                             const renderer_rect_t *ptClip)
{
    // No LOG_TRACE - R22: recursive, called per widget per frame

    /* -- [WID]25. STEP: set position, tVisible = tRect clipped, then
     * arrange children -- */
    ptW->tRect.fX = fX;
    ptW->tRect.fY = fY;
    wid_intersect(&ptW->tRect, ptClip, &ptW->tVisible);
    if (ptW->ptVTbl->pfnArrange != NULL)
    {
        ptW->ptVTbl->pfnArrange(ptW);
    }
}

/*
 * wid_paint_tree() - Paint pass: the widget, then its children in
 * insertion order.
 *
 * Parameters:
 *   ptW  [in] : Subtree root.
 *   hCtx [in] : Renderer inside a begin_draw/end_draw frame.
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - widget_paint() ([WID]33) - tested by the D2D spy paint scenarios
 */
static void wid_paint_tree(wid_widget_t *ptW, renderer_t hCtx)
{
    wid_widget_t *ptChild;

    // No LOG_TRACE - R22: recursive, called per widget per frame

    /* -- [WID]34. DISPATCH BRANCH: hidden or fully clipped -> nothing
     * drawn, subtree skipped -- */
    /* Children are clipped by this widget's tVisible, so an empty box
     * here means an empty box for the whole subtree. */
    if (ptW->bVisible == ST_FALSE
    ||  ptW->tVisible.fW <= 0.0f || ptW->tVisible.fH <= 0.0f)
    {
        return;
    }

    /* -- [WID]35. STEP: draw self, then children in insertion
     * order -- */
    if (ptW->ptVTbl->pfnPaint != NULL)
    {
        ptW->ptVTbl->pfnPaint(ptW, hCtx);
    }
    for (ptChild = ptW->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        wid_paint_tree(ptChild, hCtx);
    }
}

/*
 * wid_hit_tree() - Deepest visible widget under a point.
 *
 * Parameters:
 *   ptW    [in] : Subtree root.
 *   fX, fY [in] : Point in client-area pixels.
 *
 * Returns:
 *   The deepest widget hit, NULL if the point is outside ptW.
 *
 * This helper is currently called by:
 * - widget_hit_test() ([WID]39) - tested by the hit-test scenario
 */
static wid_widget_t *wid_hit_tree(wid_widget_t *ptW, float fX, float fY)
{
    wid_widget_t *ptChild;
    wid_widget_t *ptHit;
    wid_widget_t *ptBest;

    // No LOG_TRACE - R22: recursive, called on every mouse event

    /* -- [WID]40. DISPATCH BRANCH: hidden or point outside tVisible ->
     * no hit -- */
    if (ptW->bVisible == ST_FALSE
    ||  fX <  ptW->tVisible.fX || fX >= ptW->tVisible.fX + ptW->tVisible.fW
    ||  fY <  ptW->tVisible.fY || fY >= ptW->tVisible.fY + ptW->tVisible.fH)
    {
        return NULL;
    }

    /* -- [WID]41. RESULT: last child hit wins (drawn on top), else the
     * widget itself -- */
    ptBest = NULL;
    for (ptChild = ptW->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        ptHit = wid_hit_tree(ptChild, fX, fY);
        if (ptHit != NULL)
        {
            ptBest = ptHit;
        }
    }
    return (ptBest != NULL) ? ptBest : ptW;
}

/* ------------------------------------------------------------------
 * Root widget
 * ------------------------------------------------------------------ */

/*
 * wid_root_arrange() - Root children keep their own position, clipped
 * by the root's visible box.
 *
 * Parameters:
 *   ptSelf [in/out] : Root widget.
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - wid_arrange_tree() through g_wid_tRootVTbl ([WID]25) - tested by
 *   the root layout and window-edge scenarios
 */
static void wid_root_arrange(wid_widget_t *ptSelf)
{
    wid_widget_t *ptChild;

    // No LOG_TRACE - R22: called per frame

    /* -- [WID]27. STEP: each child keeps its own position, clipped by
     * the root -- */
    for (ptChild = ptSelf->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        wid_arrange_tree(ptChild, ptChild->tRect.fX, ptChild->tRect.fY,
                         &ptSelf->tVisible);
    }
}

/* ------------------------------------------------------------------
 * Row widget
 * ------------------------------------------------------------------ */

/*
 * wid_row_measure() - Size a WID_SIZE_FIT row from its visible
 * children.
 *
 * Parameters:
 *   ptSelf [in/out] : Row widget (children already measured).
 *   hCtx   [in]     : Unused (rows hold no text).
 *
 * Returns:
 *   ST_NO_ERROR (cannot fail).
 *
 * This helper is currently called by:
 * - wid_measure_tree() through g_wid_tRowVTbl ([WID]24) - tested by
 *   the FIT row scenarios
 */
static st_error_t wid_row_measure(wid_widget_t *ptSelf, renderer_t hCtx)
{
    wid_row_t    *ptRow;
    wid_widget_t *ptChild;
    float         fInset;
    float         fW;
    float         fH;
    int           iCount;

    // No LOG_TRACE - R22: called per frame
    (void)hCtx;

    /* -- [WID]30. STEP: width = sum of visible children + spacings,
     * height = tallest -- */
    ptRow  = (wid_row_t *)ptSelf;
    fInset = wid_inset(ptSelf);
    fW     = 0.0f;
    fH     = 0.0f;
    iCount = 0;
    for (ptChild = ptSelf->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        if (ptChild->bVisible == ST_FALSE)
        {
            continue;
        }
        fW = fW + ptChild->tRect.fW;
        if (ptChild->tRect.fH > fH)
        {
            fH = ptChild->tRect.fH;
        }
        iCount++;
    }
    if (iCount > 1)
    {
        fW = fW + ptRow->fSpacing * (float)(iCount - 1);
    }

    ptSelf->tRect.fW = fW + 2.0f * fInset;
    ptSelf->tRect.fH = fH + 2.0f * fInset;
    return ST_NO_ERROR;
}

/*
 * wid_row_arrange() - Place visible children left to right inside the
 * row's padding, fSpacing pixels apart.
 *
 * Parameters:
 *   ptSelf [in/out] : Row widget (tRect/tVisible already set).
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - wid_arrange_tree() through g_wid_tRowVTbl ([WID]25) - tested by
 *   the row placement, overflow and hidden-child scenarios
 */
static void wid_row_arrange(wid_widget_t *ptSelf)
{
    wid_row_t    *ptRow;
    wid_widget_t *ptChild;
    float         fInset;
    float         fX;
    float         fY;

    // No LOG_TRACE - R22: called per frame

    ptRow  = (wid_row_t *)ptSelf;
    fInset = wid_inset(ptSelf);
    fX     = ptSelf->tRect.fX + fInset;
    fY     = ptSelf->tRect.fY + fInset;
    for (ptChild = ptSelf->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        /* -- [WID]28. DISPATCH BRANCH: hidden child -> empty visible
         * box, takes no room -- */
        if (ptChild->bVisible == ST_FALSE)
        {
            ptChild->tVisible.fW = 0.0f;
            ptChild->tVisible.fH = 0.0f;
            continue;
        }

        /* -- [WID]29. STEP: place child after the previous one +
         * spacing, inside the padding -- */
        wid_arrange_tree(ptChild, fX, fY, &ptSelf->tVisible);
        fX = fX + ptChild->tRect.fW + ptRow->fSpacing;
    }
}

/* ------------------------------------------------------------------
 * Box painting (row and label background + border)
 * ------------------------------------------------------------------ */

/*
 * wid_box_paint() - Draw the background and border of a widget over
 * its visible box.
 *
 * Parameters:
 *   ptSelf [in] : Row or label widget.
 *   hCtx   [in] : Renderer inside a begin_draw/end_draw frame.
 *
 * Returns:
 *   Void - None (renderer_* failures are logged by the renderer)
 *
 * This helper is currently called by:
 * - wid_paint_tree() through g_wid_tRowVTbl ([WID]35) - rows
 * - wid_label_paint() ([WID]38) - labels
 *   tested by the D2D spy paint scenarios
 */
static void wid_box_paint(wid_widget_t *ptSelf, renderer_t hCtx)
{
    // No LOG_TRACE - R22: called per widget per frame

    /* -- [WID]36. DISPATCH BRANCH: opaque background -> fill the
     * visible box -- */
    if (ptSelf->tStyle.tBg.a > 0.0f)
    {
        renderer_fill_rect(hCtx, &ptSelf->tVisible, &ptSelf->tStyle.tBg);
    }

    /* -- [WID]37. DISPATCH BRANCH: border width > 0 -> outline the
     * visible box -- */
    if (ptSelf->tStyle.fBorderWidth > 0.0f)
    {
        renderer_draw_rect(hCtx, &ptSelf->tVisible, &ptSelf->tStyle.tBorder,
                           ptSelf->tStyle.fBorderWidth);
    }
}

/* ------------------------------------------------------------------
 * Label widget
 * ------------------------------------------------------------------ */

/*
 * wid_label_measure() - Size a WID_SIZE_FIT label from its text.
 *
 * Parameters:
 *   ptSelf [in/out] : Label widget.
 *   hCtx   [in]     : Renderer used to measure the text.
 *
 * Returns:
 *   ST_NO_ERROR on success, ST_ERROR if the text measure fails.
 *
 * This helper is currently called by:
 * - wid_measure_tree() through g_wid_tLabelVTbl ([WID]24) - tested by
 *   the FIT label scenarios and the measure-failure scenario
 */
static st_error_t wid_label_measure(wid_widget_t *ptSelf, renderer_t hCtx)
{
    wid_label_t *ptLabel;
    float        fInset;
    float        fTextW;
    float        fTextH;

    // No LOG_TRACE - R22: called per label per frame

    ptLabel = (wid_label_t *)ptSelf;

    /* -- [WID]31. GUARD: text measure failure -> ST_ERROR -- */
    if (renderer_measure_text(hCtx, ptLabel->szText, ptSelf->tStyle.eFont,
                              &fTextW, &fTextH) != ST_NO_ERROR)
    {
        LOG_ERROR("label text measure failed: '%.32s'", ptLabel->szText);
        return ST_ERROR;
    }

    /* -- [WID]32. STEP: size = text box + padding and border on each
     * side -- */
    fInset = wid_inset(ptSelf);
    ptSelf->tRect.fW = fTextW + 2.0f * fInset;
    ptSelf->tRect.fH = fTextH + 2.0f * fInset;
    return ST_NO_ERROR;
}

/*
 * wid_label_paint() - Draw a label: box, then its text inside the
 * padding, clipped by the label's visible box.
 *
 * Parameters:
 *   ptSelf [in] : Label widget.
 *   hCtx   [in] : Renderer inside a begin_draw/end_draw frame.
 *
 * Returns:
 *   Void - None (renderer_* failures are logged by the renderer)
 *
 * This helper is currently called by:
 * - wid_paint_tree() through g_wid_tLabelVTbl ([WID]35) - tested by
 *   the D2D spy paint and truncation scenarios
 */
static void wid_label_paint(wid_widget_t *ptSelf, renderer_t hCtx)
{
    wid_label_t     *ptLabel;
    renderer_rect_t  tInner;
    renderer_rect_t  tText;
    float            fInset;

    // No LOG_TRACE - R22: called per label per frame

    ptLabel = (wid_label_t *)ptSelf;
    wid_box_paint(ptSelf, hCtx);

    /* -- [WID]38. DISPATCH BRANCH: inner text box clipped by tVisible,
     * drawn only if not empty -- */
    fInset    = wid_inset(ptSelf);
    tInner.fX = ptSelf->tRect.fX + fInset;
    tInner.fY = ptSelf->tRect.fY + fInset;
    tInner.fW = ptSelf->tRect.fW - 2.0f * fInset;
    tInner.fH = ptSelf->tRect.fH - 2.0f * fInset;
    wid_intersect(&tInner, &ptSelf->tVisible, &tText);
    if (tText.fW > 0.0f && tText.fH > 0.0f)
    {
        renderer_draw_text(hCtx, ptLabel->szText, &tText,
                           &ptSelf->tStyle.tFg, ptSelf->tStyle.eFont,
                           RENDERER_ALIGN_LEFT);
    }
}

/* ------------------------------------------------------------------
 * Public API - creation
 * ------------------------------------------------------------------ */

st_error_t widget_root_create(const renderer_rect_t  *ptRect,
                               wid_root_t            **pptRoot)
{
    wid_root_t *ptRoot;

    /* -- [WID]1. GUARD: reject NULL ptRect/pptRoot -- */
    if (ptRect == NULL || pptRoot == NULL)
    {
        LOG_ERROR("NULL parameter: ptRect=%p pptRoot=%p",
                  (void *)ptRect, (void *)pptRoot);
        return ST_ERROR;
    }
    LOG_TRACE("ptRect=%p pptRoot=%p", (void *)ptRect, (void *)pptRoot);

    /* -- [WID]2. STEP: allocate the root, transparent default style,
     * fixed size -- */
    *pptRoot = NULL;
    ptRoot   = (wid_root_t *)mem_alloc(ST_WID_ROOT_T, 1, NULL);
    if (ptRoot == NULL)
    {
        /* No LOG_ERROR: mem_alloc() already logged */
        return ST_ERROR;
    }
    wid_init_base(WID_BASE(ptRoot), &g_wid_tRootVTbl, NULL,
                  WID_SIZE_FIXED, ptRect);

    *pptRoot = ptRoot;
    return ST_NO_ERROR;
}

st_error_t widget_row_create(const wid_style_t      *ptStyle,
                              wid_size_mode_t         eSizeMode,
                              const renderer_rect_t  *ptRect,
                              float                   fSpacing,
                              wid_row_t             **pptRow)
{
    wid_row_t *ptRow;

    /* -- [WID]3. GUARD: reject NULL ptRect/pptRow, invalid size mode,
     * spacing < 0 -- */
    if (ptRect == NULL || pptRow == NULL
    ||  (eSizeMode != WID_SIZE_FIXED && eSizeMode != WID_SIZE_FIT)
    ||  fSpacing < 0.0f)
    {
        LOG_ERROR("invalid parameter: ptRect=%p pptRow=%p eSizeMode=%d "
                  "fSpacing=%.1f", (void *)ptRect, (void *)pptRow,
                  (int)eSizeMode, fSpacing);
        return ST_ERROR;
    }
    LOG_TRACE("ptStyle=%p eSizeMode=%d fSpacing=%.1f",
              (void *)ptStyle, (int)eSizeMode, fSpacing);

    /* -- [WID]4. STEP: allocate the row, apply style (NULL = default)
     * and spacing -- */
    *pptRow = NULL;
    ptRow   = (wid_row_t *)mem_alloc(ST_WID_ROW_T, 1, NULL);
    if (ptRow == NULL)
    {
        /* No LOG_ERROR: mem_alloc() already logged */
        return ST_ERROR;
    }
    wid_init_base(WID_BASE(ptRow), &g_wid_tRowVTbl, ptStyle,
                  eSizeMode, ptRect);
    ptRow->fSpacing = fSpacing;

    *pptRow = ptRow;
    return ST_NO_ERROR;
}

st_error_t widget_label_create(const char             *szText,
                                const wid_style_t      *ptStyle,
                                wid_size_mode_t         eSizeMode,
                                const renderer_rect_t  *ptRect,
                                wid_label_t           **pptLabel)
{
    wid_label_t *ptLabel;

    /* -- [WID]5. GUARD: reject NULL szText/ptRect/pptLabel, invalid
     * size mode -- */
    if (szText == NULL || ptRect == NULL || pptLabel == NULL
    ||  (eSizeMode != WID_SIZE_FIXED && eSizeMode != WID_SIZE_FIT))
    {
        LOG_ERROR("invalid parameter: szText=%p ptRect=%p pptLabel=%p "
                  "eSizeMode=%d", (void *)szText, (void *)ptRect,
                  (void *)pptLabel, (int)eSizeMode);
        return ST_ERROR;
    }
    LOG_TRACE("text='%.32s' ptStyle=%p eSizeMode=%d",
              szText, (void *)ptStyle, (int)eSizeMode);

    /* -- [WID]6. STEP: allocate the label, apply style (NULL = default)
     * and text -- */
    *pptLabel = NULL;
    ptLabel   = (wid_label_t *)mem_alloc(ST_WID_LBL_T, 1, NULL);
    if (ptLabel == NULL)
    {
        /* No LOG_ERROR: mem_alloc() already logged */
        return ST_ERROR;
    }
    wid_init_base(WID_BASE(ptLabel), &g_wid_tLabelVTbl, ptStyle,
                  eSizeMode, ptRect);
    wid_copy_text(ptLabel->szText, szText);

    *pptLabel = ptLabel;
    return ST_NO_ERROR;
}

st_error_t widget_label_set_text(wid_label_t *ptLabel,
                                  const char  *szText)
{
    st_bool_t bLabel;

    // No LOG_TRACE - R22: may be called on every frame by a view

    /* -- [WID]7. GUARD: reject NULL params or a non-label widget -- */
    bLabel = ST_FALSE;
    if (ptLabel != NULL)
    {
        CHECK_OBJ(ptLabel, ST_WID_LBL_T, bLabel);
    }
    if (szText == NULL || bLabel == ST_FALSE)
    {
        LOG_ERROR("invalid parameter: ptLabel=%p szText=%p",
                  (void *)ptLabel, (void *)szText);
        return ST_ERROR;
    }

    /* -- [WID]8. STEP: copy the new text (UTF-8 safe truncation) -- */
    wid_copy_text(ptLabel->szText, szText);
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public API - tree management
 * ------------------------------------------------------------------ */

st_error_t widget_add_child(wid_widget_t *ptParent,
                             wid_widget_t *ptChild)
{
    wid_widget_t *ptAnc;
    wid_widget_t *ptLast;

    /* -- [WID]12. GUARD: reject NULL or non-widget pointers -- */
    if (wid_is_widget(ptParent) == ST_FALSE
    ||  wid_is_widget(ptChild)  == ST_FALSE)
    {
        LOG_ERROR("invalid parameter: ptParent=%p ptChild=%p",
                  (void *)ptParent, (void *)ptChild);
        return ST_ERROR;
    }
    LOG_TRACE("ptParent=%p ptChild=%p", (void *)ptParent, (void *)ptChild);

    /* -- [WID]13. GUARD: parent must be a container (root or row) -- */
    if (ptParent->eObject != ST_WID_ROOT_T
    &&  ptParent->eObject != ST_WID_ROW_T)
    {
        LOG_ERROR("parent %p is not a container (type %02X)",
                  (void *)ptParent, (unsigned)ptParent->eObject);
        return ST_ERROR;
    }

    /* -- [WID]14. GUARD: child must be detached, not a root, not an
     * ancestor of parent -- */
    if (ptChild->eObject == ST_WID_ROOT_T || ptChild->ptParent != NULL)
    {
        LOG_ERROR("child %p is a root or already attached", (void *)ptChild);
        return ST_ERROR;
    }
    for (ptAnc = ptParent; ptAnc != NULL; ptAnc = ptAnc->ptParent)
    {
        if (ptAnc == ptChild)
        {
            LOG_ERROR("child %p is the parent or one of its ancestors",
                      (void *)ptChild);
            return ST_ERROR;
        }
    }

    /* -- [WID]15. STEP: append child at the end of the children
     * list -- */
    ptChild->ptParent      = ptParent;
    ptChild->ptNextSibling = NULL;
    if (ptParent->ptFirstChild == NULL)
    {
        ptParent->ptFirstChild = ptChild;
    }
    else
    {
        ptLast = ptParent->ptFirstChild;
        while (ptLast->ptNextSibling != NULL)
        {
            ptLast = ptLast->ptNextSibling;
        }
        ptLast->ptNextSibling = ptChild;
    }
    return ST_NO_ERROR;
}

st_error_t widget_destroy(wid_widget_t *ptWidget,
                           st_u32_t     *puiCount)
{
    wid_widget_t **pptLink;
    st_u32_t       uiCount;

    /* -- [WID]16. GUARD: reject NULL or non-widget pointer -- */
    if (wid_is_widget(ptWidget) == ST_FALSE)
    {
        LOG_ERROR("invalid parameter: ptWidget=%p", (void *)ptWidget);
        return ST_ERROR;
    }
    LOG_TRACE("ptWidget=%p", (void *)ptWidget);

    /* -- [WID]17. STEP: unlink the widget from its parent's children
     * list -- */
    if (ptWidget->ptParent != NULL)
    {
        pptLink = &ptWidget->ptParent->ptFirstChild;
        while (*pptLink != NULL && *pptLink != ptWidget)
        {
            pptLink = &(*pptLink)->ptNextSibling;
        }
        if (*pptLink == ptWidget)
        {
            *pptLink = ptWidget->ptNextSibling;
        }
        ptWidget->ptParent = NULL;
    }

    /* -- [WID]18. STEP: release the subtree, report the released
     * count -- */
    uiCount = 0u;
    wid_destroy_tree(ptWidget, &uiCount);
    if (puiCount != NULL)
    {
        *puiCount = uiCount;
    }
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public API - frame pipeline
 * ------------------------------------------------------------------ */

st_error_t widget_layout(wid_widget_t *ptWidget,
                          renderer_t    hCtx)
{
    const renderer_rect_t *ptClip;

    // No LOG_TRACE - R22: called on every frame

    /* -- [WID]20. GUARD: reject NULL params or non-widget pointer -- */
    if (wid_is_widget(ptWidget) == ST_FALSE || hCtx == NULL)
    {
        LOG_ERROR("invalid parameter: ptWidget=%p hCtx=%p",
                  (void *)ptWidget, (void *)hCtx);
        return ST_ERROR;
    }

    /* -- [WID]21. STEP: measure pass (bottom-up), stop on first measure
     * error -- */
    if (wid_measure_tree(ptWidget, hCtx) != ST_NO_ERROR)
    {
        return ST_ERROR;
    }

    /* -- [WID]22. STEP: arrange pass, clipped by parent's visible box
     * or own box -- */
    ptClip = (ptWidget->ptParent != NULL)
             ? &ptWidget->ptParent->tVisible
             : &ptWidget->tRect;
    wid_arrange_tree(ptWidget, ptWidget->tRect.fX, ptWidget->tRect.fY,
                     ptClip);
    return ST_NO_ERROR;
}

st_error_t widget_paint(wid_widget_t *ptWidget,
                         renderer_t    hCtx)
{
    // No LOG_TRACE - R22: called on every frame

    /* -- [WID]33. GUARD: reject NULL params or non-widget pointer -- */
    if (wid_is_widget(ptWidget) == ST_FALSE || hCtx == NULL)
    {
        LOG_ERROR("invalid parameter: ptWidget=%p hCtx=%p",
                  (void *)ptWidget, (void *)hCtx);
        return ST_ERROR;
    }

    wid_paint_tree(ptWidget, hCtx);
    return ST_NO_ERROR;
}

st_error_t widget_hit_test(wid_widget_t  *ptWidget,
                            float          fX,
                            float          fY,
                            wid_widget_t **pptHit)
{
    // No LOG_TRACE - R22: called on every mouse event

    /* -- [WID]39. GUARD: reject NULL params or non-widget pointer -- */
    if (wid_is_widget(ptWidget) == ST_FALSE || pptHit == NULL)
    {
        LOG_ERROR("invalid parameter: ptWidget=%p pptHit=%p",
                  (void *)ptWidget, (void *)pptHit);
        return ST_ERROR;
    }

    *pptHit = wid_hit_tree(ptWidget, fX, fY);
    return ST_NO_ERROR;
}
