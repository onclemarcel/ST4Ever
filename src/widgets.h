/*
 * widgets.h - ST4Ever GUI Widgets Library (UC34.1)
 *
 * A small retained-mode widget tree that owns the renderer_*() calls
 * drawing the *content* of a GUI view. Every gui_window_t owns a root
 * widget (created by gui_open_window(), released by gui_close_window()
 * and gui_shutdown()); a view attaches its own widgets under it.
 *
 * Available widgets:
 *   - Root  : transparent container, children keep their own position
 *   - Row   : horizontal container, children laid out one after the
 *             other with a fixed spacing and an inner padding
 *   - Label : UTF-8 text in a box, optional background and border,
 *             fixed size or sized to its text (WID_SIZE_FIT)
 *
 * Frame pipeline (gui_draw_widgets() -> widget_layout() + widget_paint()):
 *   1. measure  - bottom-up : WID_SIZE_FIT widgets compute their size
 *                 (labels via renderer_measure_text(), rows from their
 *                 children)
 *   2. arrange  - top-down  : containers place their children, every
 *                 widget gets tVisible = tRect clipped by its ancestors
 *   3. paint    - pre-order : parent first, then children in insertion
 *                 order (a later sibling is drawn on top)
 *
 * Threading (R4): the root is created before the window thread starts
 * and destroyed after it is joined. Any other widget is created,
 * modified and destroyed on the window thread only (from the view's
 * event callback) - widgets.c holds no lock.
 *
 * Coordinates are absolute, in client-area pixels.
 */

#ifndef WIDGETS_H
#define WIDGETS_H

#include "common.h"
#include "renderer.h"

#define ST_WID_LBL_MAX_STR      256     /* label text buffer, incl. NUL */

/* Cast any concrete widget pointer to its generic base (first member) */
#define WID_BASE(pt)            ((wid_widget_t *)(pt))

typedef struct wid_widget_s wid_widget_t;

/* ------------------------------------------------------------------
 * Size mode
 * ------------------------------------------------------------------ */
typedef enum wid_size_mode_s
{
    WID_SIZE_FIXED = 0,     /* tRect.fW/fH given by the caller          */
    WID_SIZE_FIT   = 1      /* computed at layout time from the content */
} wid_size_mode_t;

/* ------------------------------------------------------------------
 * Widget style
 * ------------------------------------------------------------------ */
typedef struct wid_style_s
{
    renderer_color_t    tBg;            /* alpha 0 -> transparent       */
    renderer_color_t    tFg;            /* text colour                  */
    renderer_color_t    tBorder;        /* border colour                */
    float               fBorderWidth;   /* <= 0 -> no border            */
    renderer_font_id_t  eFont;          /* text font                    */
    float               fPadding;       /* inner margin, each side, px  */
} wid_style_t;

/* ------------------------------------------------------------------
 * Widget vtable - per-type behaviour, NULL entry = nothing to do
 * ------------------------------------------------------------------ */
typedef struct wid_vtable_s
{
    /* Compute tRect.fW/fH of a WID_SIZE_FIT widget (children already
     * measured) */
    st_error_t (*pfnMeasure)(wid_widget_t *ptSelf, renderer_t hCtx);
    /* Place the children of a container (tRect/tVisible already set) */
    void       (*pfnArrange)(wid_widget_t *ptSelf);
    /* Draw the widget itself (children are drawn by widget_paint()) */
    void       (*pfnPaint)  (wid_widget_t *ptSelf, renderer_t hCtx);
} wid_vtable_t;

/* ------------------------------------------------------------------
 * Generic widget - first member of every concrete widget
 * ------------------------------------------------------------------ */
struct wid_widget_s
{
    st_u32_t             ulMagic;       /* Magic ST4Ever OO-like tag    */
    st_object_t          eObject;       /* ST_WID_xxx_T                 */
    const wid_vtable_t  *ptVTbl;        /* per-type behaviour           */
    wid_widget_t        *ptParent;      /* NULL for a detached widget   */
    wid_widget_t        *ptFirstChild;  /* containers only              */
    wid_widget_t        *ptNextSibling; /* insertion order = draw order */
    renderer_rect_t      tRect;         /* absolute box after layout    */
    renderer_rect_t      tVisible;      /* tRect clipped by ancestors   */
    wid_style_t          tStyle;
    wid_size_mode_t      eSizeMode;
    st_bool_t            bVisible;      /* ST_FALSE: not drawn, no room */
    int                  iId;           /* free for the owning view     */
    void                *pUserData;     /* free for the owning view     */
};

/* Root: transparent container, children keep their own position */
typedef struct wid_root_s
{
    wid_widget_t    tBase;
} wid_root_t;

/* Row: children placed left to right, fSpacing pixels apart */
typedef struct wid_row_s
{
    wid_widget_t    tBase;
    float           fSpacing;
} wid_row_t;

/* Label: UTF-8 text */
typedef struct wid_label_s
{
    wid_widget_t    tBase;
    char            szText[ST_WID_LBL_MAX_STR];
} wid_label_t;

/* ------------------------------------------------------------------
 * Creation / tree management
 * ------------------------------------------------------------------ */

/*
 * widget_root_create() - Create a root widget (transparent, fixed size).
 *
 * Parameters:
 *   ptRect  [in]  : Initial bounds (gui_draw_widgets() resyncs them to
 *                   the window client size on every frame).
 *   pptRoot [out] : Receives the new root, NULL on failure.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on NULL parameter or allocation failure.
 */
st_error_t widget_root_create(const renderer_rect_t  *ptRect,
                               wid_root_t            **pptRoot);

/*
 * widget_row_create() - Create a horizontal container.
 *
 * Parameters:
 *   ptStyle   [in]  : Style, NULL = default style.
 *   eSizeMode [in]  : WID_SIZE_FIT = sized to its visible children,
 *                     WID_SIZE_FIXED = ptRect size (children overflowing
 *                     it are clipped at its edge).
 *   ptRect    [in]  : Position (and size if WID_SIZE_FIXED).
 *   fSpacing  [in]  : Gap in pixels between two visible children (>= 0).
 *   pptRow    [out] : Receives the new row, NULL on failure.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on NULL parameter, negative spacing, invalid size mode
 *               or allocation failure.
 */
st_error_t widget_row_create(const wid_style_t      *ptStyle,
                              wid_size_mode_t         eSizeMode,
                              const renderer_rect_t  *ptRect,
                              float                   fSpacing,
                              wid_row_t             **pptRow);

/*
 * widget_label_create() - Create a text label.
 *
 * Parameters:
 *   szText    [in]  : UTF-8 text, truncated to ST_WID_LBL_MAX_STR - 1
 *                     bytes on a character boundary.
 *   ptStyle   [in]  : Style, NULL = default style.
 *   eSizeMode [in]  : WID_SIZE_FIT = text size + padding + border,
 *                     WID_SIZE_FIXED = ptRect size (text clipped).
 *   ptRect    [in]  : Position (and size if WID_SIZE_FIXED).
 *   pptLabel  [out] : Receives the new label, NULL on failure.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on NULL parameter, invalid size mode or allocation
 *               failure.
 */
st_error_t widget_label_create(const char             *szText,
                                const wid_style_t      *ptStyle,
                                wid_size_mode_t         eSizeMode,
                                const renderer_rect_t  *ptRect,
                                wid_label_t           **pptLabel);

/*
 * widget_label_set_text() - Replace a label's text (same truncation
 * rule as widget_label_create()).
 *
 * Parameters:
 *   ptLabel [in/out] : Target label.
 *   szText  [in]     : New UTF-8 text.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on NULL parameter or if ptLabel is not a label.
 */
st_error_t widget_label_set_text(wid_label_t *ptLabel,
                                  const char  *szText);

/*
 * widget_add_child() - Append a widget at the end of a container's
 * children (drawn after, i.e. on top of, its earlier siblings).
 *
 * Parameters:
 *   ptParent [in/out] : Container (root or row).
 *   ptChild  [in/out] : Detached widget, not a root.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on NULL parameter, non-container parent, root or
 *               already-attached child, or ptChild == ptParent.
 */
st_error_t widget_add_child(wid_widget_t *ptParent,
                             wid_widget_t *ptChild);

/*
 * widget_destroy() - Detach a widget from its parent and release it
 * together with its whole subtree. The caller's pointer becomes
 * dangling and must be reset to NULL.
 *
 * Parameters:
 *   ptWidget [in]  : Widget to release.
 *   puiCount [out] : Optional (NULL allowed) - number of widgets
 *                    released, ptWidget included.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    if ptWidget is NULL or not a registered widget.
 */
st_error_t widget_destroy(wid_widget_t *ptWidget,
                           st_u32_t     *puiCount);

/* ------------------------------------------------------------------
 * Frame pipeline
 * ------------------------------------------------------------------ */

/*
 * widget_layout() - Measure then arrange a widget and its subtree.
 *
 * The widget keeps its own tRect position; it is clipped by its
 * parent's tVisible if it has a parent, by its own tRect otherwise.
 *
 * Parameters:
 *   ptWidget [in/out] : Subtree root (usually the window root).
 *   hCtx     [in]     : Renderer used to measure text.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on NULL parameter, non-widget pointer or text measure
 *               failure.
 */
st_error_t widget_layout(wid_widget_t *ptWidget,
                          renderer_t    hCtx);

/*
 * widget_paint() - Draw a laid-out widget and its visible subtree.
 * Widgets that are hidden or entirely clipped draw nothing.
 *
 * Parameters:
 *   ptWidget [in] : Subtree root.
 *   hCtx     [in] : Renderer inside a begin_draw/end_draw frame.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on NULL parameter or non-widget pointer.
 */
st_error_t widget_paint(wid_widget_t *ptWidget,
                         renderer_t    hCtx);

/*
 * widget_hit_test() - Find the deepest visible widget under a point,
 * using the tVisible boxes of the last layout. Among overlapping
 * siblings, the last one (drawn on top) wins.
 *
 * Parameters:
 *   ptWidget [in]  : Subtree root.
 *   fX, fY   [in]  : Point in client-area pixels.
 *   pptHit   [out] : Deepest widget hit, NULL if the point is outside
 *                    ptWidget's visible box.
 *
 * Returns:
 *   ST_NO_ERROR on success (hit or not).
 *   ST_ERROR    on NULL parameter or non-widget pointer.
 */
st_error_t widget_hit_test(wid_widget_t  *ptWidget,
                            float          fX,
                            float          fY,
                            wid_widget_t **pptHit);

#endif /* WIDGETS_H */
