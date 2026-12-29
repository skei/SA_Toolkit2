#ifndef sat_gui_queues_included
#define sat_gui_queues_included
//----------------------------------------------------------------------

#include "sat.h"
#include "gui/sat_painter.h"
#include "gui/sat_widget.h"
#include "gui/widget/sat_root_widget.h"

//#include "extern/cameron314/concurrentqueue.h"
//#include "extern/cameron314/readerwriterqueue.h"

//----------------------------------------------------------------------
//
//
//
//----------------------------------------------------------------------

/*
  SAT_WINDOW_BUFFERED:  widgets are drawn one by one, so we need to know which ones to redraw
  not buffered:         everything is redrawn from the root widget, so a flag is enough
*/

class SAT_GuiQueues {

  typedef moodycamel::ConcurrentQueue<SAT_Widget*>    SAT_RealignQueue;

  #ifdef SAT_WINDOW_BUFFERED
    typedef moodycamel::ConcurrentQueue<SAT_Widget*>    SAT_RedrawQueue;
    typedef moodycamel::ReaderWriterQueue<SAT_Widget*>  SAT_PaintQueue;
  #endif

//------------------------------
private:
//------------------------------

  SAT_RealignQueue    MRealignQueue;

  #ifdef SAT_WINDOW_BUFFERED
    SAT_RedrawQueue   MRedrawQueue;
    SAT_PaintQueue    MPaintQueue;
  #else
    sat_atomic_bool_t MNeedsRedraw { false };
  #endif

//----------------------------------------------------------------------
public: // realign
//----------------------------------------------------------------------

  // called from
  //   SAT_Window.on_WidgetListener_realign()

  bool queueRealign(SAT_Widget* AWidget) {
    return MRealignQueue.enqueue(AWidget);
  }

  //----------

  // called from
  //   SAT_Window.paint()
  //   SAT_Window.paintRoot()
  //
  // call on_Widget_realign for every widget in the realign queue
  // (unless it has already been realigned this frame)

  uint32_t flushRealignWidgets(uint32_t AFrame) {
    uint32_t num_queued = 0;
    uint32_t num_realigned = 0;
    SAT_Widget* widget;
    while (MRealignQueue.try_dequeue(widget)) {
      num_queued += 1;
      if (widget->MLastRealignedFrame != AFrame) {
        widget->MLastRealignedFrame = AFrame;
        num_realigned += 1;
        widget->on_Widget_realign();
      }
    }
    SAT_GLOBAL.ANALYTICS.report_RealignQueue_num_queued(num_queued);
    SAT_GLOBAL.ANALYTICS.report_RealignQueue_num_realigned(num_realigned);
    return num_realigned;
  }

//----------------------------------------------------------------------
public: // redraw
//----------------------------------------------------------------------

  // called from
  //   SAT_Window.on_Window_show()
  //   SAT_Window.on_WidgetListener_redraw()

  void queueRedraw(SAT_Widget* AWidget) {
    #ifdef SAT_WINDOW_BUFFERED
      MRedrawQueue.enqueue(AWidget);
    #else
      MNeedsRedraw = true;
    #endif
  }

  //----------

  // called from
  //   SAT_Window.on_Window_timer
  //
  // returns the rect that needs repainting (empty if nothing to do)
  // buffered:      move all widgets over to paint queue
  // not buffered:  the rect of the root widget

  SAT_Rect flushRedrawToPaint(SAT_RootWidget* ARoot) {
    SAT_Rect rect = {0,0,0,0};
    #ifdef SAT_WINDOW_BUFFERED
      SAT_Widget* widget;
      while (MRedrawQueue.try_dequeue(widget)) {
        MPaintQueue.enqueue(widget);
        rect.combine(widget->getRect());
      }
    #else
      if (MNeedsRedraw.exchange(false)) {
        if (ARoot) rect = ARoot->getRect();
      }
    #endif
    return rect;
  }

//----------------------------------------------------------------------
public: // paint
//----------------------------------------------------------------------

  // called from
  //   SAT_Window.paint()
  //   SAT_Window.paintRoot()
  //
  // if root is not null, just draw root (and flush paint queue)
  // else draw paint queue, one by one

  uint32_t flushPaintWidgets(SAT_PaintContext* AContext, SAT_RootWidget* ARoot=nullptr) {
    uint32_t num_queued = 0;
    uint32_t num_painted = 0;
    if (ARoot) {
      #ifdef SAT_WINDOW_BUFFERED
        SAT_Widget* widget;
        while (MPaintQueue.try_dequeue(widget)) num_queued += 1;
      #endif
      ARoot->on_Widget_paint(AContext);
      num_painted = 1;
    }
    else {
      #ifdef SAT_WINDOW_BUFFERED
        SAT_Painter* painter = AContext->painter;
        SAT_Widget* widget;
        while (MPaintQueue.try_dequeue(widget)) {
          num_queued += 1;
          if (widget && (widget->MLastPaintedFrame != AContext->counter)) {
            widget->MLastPaintedFrame = AContext->counter;
            num_painted += 1;
            // TODO: are we sure we need to do this for every widget?
            SAT_Rect cliprect = widget->findParentClipRect(widget->getRect());
            painter->pushClip(cliprect);
            widget->on_Widget_paint(AContext);
            painter->popClip();
          }
        }
      #endif
    }
    SAT_GLOBAL.ANALYTICS.report_PaintQueue_num_queued(num_queued);
    SAT_GLOBAL.ANALYTICS.report_PaintQueue_num_realigned(num_painted);
    return num_painted;
  }

};

//----------------------------------------------------------------------
#endif
