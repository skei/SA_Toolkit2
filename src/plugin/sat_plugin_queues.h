#ifndef sat_plugin_queues_included
#define sat_plugin_queues_included
//----------------------------------------------------------------------
/*
  from host   to audio: automation, modulation, notes, ..
  from host   to gui:   automation, modulation

  from gui    to audio: knobs (params)
  from gui    to host:  knobs (param_fvalue)

  from audio  to gui:   [vu, spectrum..]
  from audio  to host:  knobs (param value, via gui to audio),
                        note events (note effect)
                        synth voice (note end)
*/
//----------------------------------------------------------------------

#include "sat.h"
//#include "plugin/processor/sat_process_context.h"
#include "plugin/sat_plugin_base.h"
#include "plugin/sat_editor.h"
#include "plugin/sat_parameter.h"
#include "plugin/sat_processor.h"

//----------------------------------------------------------------------

/*
  a parameter only has one value, so there is no need to queue all the changes.. the reader only
  wants the last one.. each parameter has a 'changed' flag for each direction (see SAT_Parameter)

  queue.. : sets the flag (after the value is set)
  flush.. : goes through all the parameters, clears the flags, and passes on the changed values

  nothing is allocated, and nothing can grow or become full
  only one thread should flush each direction
*/

//----------------------------------------------------------------------

class SAT_PluginQueues {

#ifndef SAT_NO_GUI

//----------------------------------------------------------------------
public: // host -> gui
//----------------------------------------------------------------------

  // when parameter is updated (via process()),
  // we need to tell the gui about it
  // the value itself is already set (SAT_Parameter.setValue)

  //----------

  // called from [audio]
  //   SAT_Plugin.on_ProcessorListener_updateParamFromHostToGui
  //   (from SAT_Processor.processParamValueEvent)

  void queueParamFromHostToGui(SAT_Parameter* AParameter) {
    AParameter->setValueChangedForGui();
  }

  //----------

  // called from [gui]
  //   SAT_Plugin.on_EditorListener_timer

  void flushParamFromHostToGui(SAT_ParameterArray* AParameters, SAT_Editor* AEditor) {
    uint32_t count = 0;
    uint32_t num = AParameters->size();
    for (uint32_t i=0; i<num; i++) {
      SAT_Parameter* parameter = AParameters->getItem(i);
      if (parameter->clearValueChangedForGui()) {
        count += 1;
        if (AEditor) AEditor->updateParameterFromHost(parameter,parameter->getNormalizedValue());
      }
    }
    SAT_GLOBAL.ANALYTICS.report_ParamFromHostToGui_count(count);
  }

  //------------------------------
  //
  //------------------------------

  // when parameter is modulated (via process()),
  // we need to tell the gui about it
  // the modulation itself is already set (SAT_Parameter.setModulation)

  //----------

  // called from [audio]
  //   SAT_Plugin.on_ProcessorListener_updateModFromHostToGui
  //   (from SAT_Processor.processParamModEvent)

  void queueModFromHostToGui(SAT_Parameter* AParameter) {
    AParameter->setModulationChangedForGui();
  }

  //----------

  // called from [gui]
  //   SAT_Plugin.on_EditorListener_timer

  void flushModFromHostToGui(SAT_ParameterArray* AParameters, SAT_Editor* AEditor) {
    uint32_t count = 0;
    uint32_t num = AParameters->size();
    for (uint32_t i=0; i<num; i++) {
      SAT_Parameter* parameter = AParameters->getItem(i);
      if (parameter->clearModulationChangedForGui()) {
        count += 1;
        if (AEditor) AEditor->updateModulationFromHost(parameter,parameter->getNormalizedModulation());
      }
    }
    SAT_GLOBAL.ANALYTICS.report_ModFromHostToGui_count(count);
  }

//----------------------------------------------------------------------
public: // gui -> host, gui -> audio
//----------------------------------------------------------------------

  // when a widget on the gui is tweaked, and the widget is connected to a parameter
  // we need to tell both the processor (audio thread) and the host about it

  //----------

  // called from [gui]
  //   SAT_Plugin.on_EditorListener_update
  //   (from SAT_EmbeddedEditor.on_windowListener_update)
  //        (SAT_WidgetWindow.on_widgetListener_update)
  //        (SAT_RootWidget.do_Widget_update)

  void queueParamFromGui(SAT_Parameter* AParameter, sat_param_t AValue) {
    AParameter->setGuiValue(AValue);
    AParameter->setGuiValueChangedForAudio();
    AParameter->setGuiValueChangedForHost();
  }

  //----------

  // called from [audio]
  //   SAT_Plugin.process

  void flushParamFromGuiToAudio(SAT_ParameterArray* AParameters, SAT_Processor* AProcessor) {
    uint32_t count = 0;
    uint32_t num = AParameters->size();
    for (uint32_t i=0; i<num; i++) {
      SAT_Parameter* parameter = AParameters->getItem(i);
      if (parameter->clearGuiValueChangedForAudio()) {
        count += 1;
        clap_event_param_value_t event;
        event.header.size     = sizeof(clap_event_param_value_t);
        event.header.time     = 0;
        event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        event.header.type     = CLAP_EVENT_PARAM_VALUE;
        event.header.flags    = 0; // CLAP_EVENT_IS_LIVE, CLAP_EVENT_DONT_RECORD
        event.param_id        = i;
        event.cookie          = nullptr; // set?
        event.note_id         = -1;
        event.port_index      = -1;
        event.channel         = -1;
        event.key             = -1;
        event.value           = parameter->getGuiValue();
        AProcessor->processParamValueEvent(&event);
      }
    }
    SAT_GLOBAL.ANALYTICS.report_ParamFromGuiToAudio_count(count);
  }

  //----------

  // called from [audio]
  //   SAT_Plugin.updateProcessorAfterStateLoad

  void clearParamFromGuiToAudio(SAT_ParameterArray* AParameters) {
    uint32_t num = AParameters->size();
    for (uint32_t i=0; i<num; i++) AParameters->getItem(i)->clearGuiValueChangedForAudio();
  }

  //----------

  // called from [audio]
  //   SAT_Plugin.process

  // AStateLoaded: a state was loaded since last time, so the gui values could be older than
  // the loaded ones. send the current values instead

  void flushParamFromGuiToHost(SAT_ProcessContext* AContext, bool AStateLoaded=false) {
    SAT_ParameterArray* parameters = AContext->parameters;
    uint32_t count = 0;
    uint32_t blocksize = AContext->process->frames_count;
    const clap_output_events_t* out_events = AContext->process->out_events;
    uint32_t num = parameters->size();
    for (uint32_t index=0; index<num; index++) {
      SAT_Parameter* parameter = parameters->getItem(index);
      if (!parameter->clearGuiValueChangedForHost()) continue;
      count += 1;
      sat_param_t value = parameter->getGuiValue();
      if (AStateLoaded) value = parameter->getValue();
      // gesture begin
      {
        clap_event_param_gesture_t event;
        event.header.size     = sizeof(clap_event_param_gesture_t);
        event.header.time     = blocksize - 1; //0; // should this be (blocksize-1), since we're called at the end of the audioblock?
        event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        event.header.type     = CLAP_EVENT_PARAM_GESTURE_BEGIN;
        event.header.flags    = 0;
        event.param_id        = index;
        const clap_event_header_t* header = (const clap_event_header_t*)&event;
        out_events->try_push(out_events,header);
      }
      // param value
      {
        clap_event_param_value_t event;
        event.header.size     = sizeof(clap_event_param_value_t);
        event.header.time     = blocksize - 1; //0; // same here (blocksize-1)
        event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        event.header.type     = CLAP_EVENT_PARAM_VALUE;
        event.header.flags    = 0; // CLAP_EVENT_IS_LIVE, CLAP_EVENT_DONT_RECORD
        event.param_id        = index;
        event.cookie          = parameter->getCookie(); // reaper needs the event.cookie ??
        event.note_id         = -1;
        event.port_index      = -1;
        event.channel         = -1;
        event.key             = -1;
        event.value           = value;
        // to host..
        const clap_event_header_t* header = (const clap_event_header_t*)&event;
        out_events->try_push(out_events,header);
      }
      // gesture end
      {
        clap_event_param_gesture_t event;
        event.header.size     = sizeof(clap_event_param_gesture_t);
        event.header.time     = blocksize - 1; //0; // ..and here (blocksize-1)
        event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        event.header.type     = CLAP_EVENT_PARAM_GESTURE_END;
        event.header.flags    = 0;
        event.param_id        = index;
        const clap_event_header_t* header = (const clap_event_header_t*)&event;
        out_events->try_push(out_events,header);
      }
    } // for
    SAT_GLOBAL.ANALYTICS.report_ParamFromGuiToHost_count(count);
  }

#endif // no gui

//----------------------------------------------------------------------
// audio -> host
//----------------------------------------------------------------------

  // when a note has reached its end (envelope faded out, etc)
  // we need to tell the host about it
  // handled in SAT_VoiceProcessor.postProcessEvents()

};

//----------------------------------------------------------------------
#endif
