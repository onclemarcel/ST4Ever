/*
 * widgets.h - ST4Ever GUI Widgets Library
 *
 * Defines the generic widget structure and associated vTable functions
 *
 * Available widgets
 *   - Label : text embedded into a rectangle
 *
 * Generic functions for widgets:
 *  - paint() : activated on GUI_EVT_PAINT events & GUI rendering functions
 *  - destroy() : called to deallocate widget memory
 *
 */

#ifndef WIDGETS_H
#define WIDGETS_H

#include "common.h"
#include "renderer.h"

typedef struct wid_widget_s wid_widget_t;

#define ST_WID_LBL_MAX_STR  	256

/* ------------------------------------------------------------------
 * Widget Style structure
 * ------------------------------------------------------------------ */
typedef struct wid_style_s
{
    renderer_color_t 	bg;
	renderer_color_t 	fg;
	renderer_color_t 	border;
	float            	borderWidth;
	renderer_font_id_t  font;

} wid_style_t;

/* ------------------------------------------------------------------
 * Widget vtable
 * ------------------------------------------------------------------ */
typedef struct wid_vtable_s
{
    void (*paint)  (wid_widget_t *self, renderer_t hCtx);
	void (*destroy)(wid_widget_t *self);

} wid_vtable_t;

/* ------------------------------------------------------------------
 * The generic Widget structure
 * ------------------------------------------------------------------ */
struct wid_widget_s
{
	wid_vtable_t     vTbl;
    renderer_rect_t  rect;
	wid_style_t   	 style; 	
	st_bool_t        isVisible;
};

/* ------------------------------------------------------------------
 * Root Widget = a generic widget with children
 * ------------------------------------------------------------------ */
typedef struct wid_root_s
{
    st_u32_t    ulMagic;                /* Magic ST4Ever OO-like tag */
    st_object_t eObject;                /* Object type for tests     */

    wid_widget_t  base;
	void         *children;
} wid_root_t;

/* ------------------------------------------------------------------
 * Label
 * ------------------------------------------------------------------ */
typedef struct wid_label_s
{
    st_u32_t    ulMagic;                /* Magic ST4Ever OO-like tag */
    st_object_t eObject;                /* Object type for tests     */

    wid_widget_t  base;
	char          text[ST_WID_LBL_MAX_STR];
	st_bool_t     isBorder;
	
} wid_label_t;

/*
 * widget_root_create() - creates GUIs root widget with default
 *						  style with bounds provided by the caller
 *
 * Parameters:
 *   rect   [IN]  : the label rectangular bounds
 *   widget [OUT] : pointer to the root widget
 *
 * Returns:
 *   ST_ERROR is case of any error and NULL pointer returned
 *   ST_NO_ERROR otherwise, when pointer to widget is returned
 *
 */
 st_error_t widget_root_create(renderer_rect_t *rect,
						  	   wid_root_t   **widget);

/*
 * widget_label_create() - creates a label widget from given text, 
 *                         style, and size
 *
 * Parameters:
 *   text  [IN]  : the label text
 *   style [IN]  : a pointer to a wid_style_t structure
 *   rect  [IN]  : the label rectangular bounds
 *   label [OUT] : pointer to the label widget
 *
 * Returns:
 *   ST_ERROR is case of any error and NULL pointer returned
 *   ST_NO_ERROR otherwise, when pointer to label is returned
 *
 */
 st_error_t widget_label_create(char            *text, 
							    wid_style_t     *style,
							    renderer_rect_t *rect,
								wid_label_t    **label);
								 
#endif /* WIDGETS_H */
