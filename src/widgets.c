/*
 * widgets.c - ST4Ever GUI Widgets Library
 *
 * Available widgets
 *   - Label : text embedded into a rectangle
 * *
 */

#include "widgets.h"
#include "trace.h"

/* ------------------------------------------------------------------
 * GUI default style for root widget
 * ------------------------------------------------------------------ */
static const renderer_color_t g_wid_cBackground = {0.75f, 0.75f, 0.75f, 1.0f};
static const renderer_color_t g_wid_cForeground = {0.95f, 0.95f, 0.95f, 1.0f};
static const renderer_color_t g_wid_cBorder     = {0.50f, 0.50f, 0.50f, 1.0f};

static const wid_style_t    g_wid_default_style = {g_wid_cBackground,
											       g_wid_cForeground,
											       g_wid_cBorder,
											       1,			 	
											       RENDERER_FONT_MONO
										          };


/* ------------------------------------------------------------------
 * Generic widget helpers
 * ------------------------------------------------------------------ */
/*
 * set_widget_base_attributes() - sets style & bounds of the widget
 *
 * Parameters:
 *   widget [IN] : pointer to the widget
 *   style  [IN] : a pointer to a wid_style_t structure
 *   rect   [IN] : the label rectangular bounds
 *
 * Returns:
 *   ST_ERROR is case of any error and NULL pointer returned
 *   ST_NO_ERROR otherwise, widget attributes are updated
 *
 * This helper is currently called by:
 * - widget_root_create()  - on each GUI window & root widget creation
 * - widget_label_create() - on label creation
 * 
 */
static st_error_t set_widget_base_attributes(wid_widget_t      *widget, 
									         const wid_style_t *style, 
									         renderer_rect_t   *rect)
{
	// No LOG_TRACE - R22: Called every time a widget is created
	
	/* -- [WID]4. GUARD: NULL widget returns an error -- */
	if (widget == NULL || rect == NULL || style == NULL)
	{
		LOG_ERROR("NULL paramter: widget=%p, rect=%p, style=%p",
									(void*)widget, (void*)rect, (void*)style);
		return ST_ERROR;
	}
	
	/* -- [WID]5. STEP: Apply the given style & bounds on widget -- */
	widget->style = *style;
	widget->rect  = *rect;
	
	return ST_NO_ERROR;
}


/* ------------------------------------------------------------------
 * Label widget
 * ------------------------------------------------------------------ */
	
/* ------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------ */
 st_error_t widget_label_create(char            *text, 
							    wid_style_t     *style,
							    renderer_rect_t *rect,
								wid_label_t    **label)
{
	LOG_TRACE("text=%p, style=%p, rect=%p, label=%p", 
	               (void*)text, (void*)style, (void*)rect, (void*)label);
	
	/* -- [WID]1. GUARD: NULL parameters for label_create() -- */
	if (text == NULL || rect == NULL || label == NULL || style == NULL)
	{
		// No LOG_ERROR, see LOG_TRACE above
		return ST_ERROR;
	}
	
	/* -- [WID]2. STEP: Create label structure and set label text -- */
	*label = mem_alloc(ST_WID_LBL_T, 1, NULL);
	if (*label == NULL)
	{
		// No LOG_ERROR, already done by mem_alloc()
		return ST_ERROR;
	}
	
	snprintf((*label)->text, ST_WID_LBL_MAX_STR, text);
	
	/* -- [WID]3. STEP: Setup the based widget attributes -- */	
	return set_widget_base_attributes((wid_widget_t*)&((*label)->base), style, rect);
}
								 
/* ------------------------------------------------------------------
 * Root widget
 * ------------------------------------------------------------------ */

void widget_root_paint(wid_widget_t* self, renderer_t hCtx)
{
	LOG_TRACE("Painting Root Widget (self=%p, hCtx=%p)", (void*)self, (void*)hCtx);
}

void widget_root_destroy(wid_widget_t* self)
{
	LOG_TRACE("Destroying Root Widget (self=%p)", (void*)self);
	free(self);
}


/* ------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------ */
 st_error_t widget_root_create(renderer_rect_t *rect,
								wid_root_t  **widget)
{
	LOG_TRACE("rect=%p, widget=%p", (void*)rect, (void*)widget);
	
	/* -- [WID]6. GUARD: NULL parameters for root_create() -- */
	if (rect == NULL || widget == NULL)
	{
		// No LOG_ERROR, see LOG_TRACE above
		return ST_ERROR;
	}
	
	/* -- [WID]7. STEP: Create root widget structure -- */
	*widget = mem_alloc(ST_WID_ROOT_T, 1, NULL);
	if (*widget == NULL)
	{
		// No LOG_ERROR, already done by mem_alloc()
		return ST_ERROR;
	}

	(*widget)->base.isVisible = ST_TRUE;
	(*widget)->base.vTbl.destroy = widget_root_destroy;
	(*widget)->base.vTbl.paint = widget_root_paint;
	
	/* -- [WID]8. STEP: Setup the based widget attributes -- */	
	return set_widget_base_attributes((wid_widget_t*)&((*widget)->base), 
											    &g_wid_default_style, rect);
}
								 


