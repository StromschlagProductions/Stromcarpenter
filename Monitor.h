#pragma once

// Hardware timestamps are queued on the MIDI thread. Only the audio thread
// delivers messages to the chosen VST, and only during preview.
struct PreviewInput final : MidiInputCallback {
    MidiKeyboardState keys;
    MidiMessageCollector queue;
    MidiBuffer block;
    int previous=-1;
    bool resetPending=false;
    std::array<bool,128> held{};
    void prepare(double rate){
        queue.reset(rate);
        queue.ensureStorageAllocated(8192);
        block.ensureSize(8192);
        resetPending=true;
    }
    void handleIncomingMidiMessage(MidiInput*,const MidiMessage& in) override {
        if(!(in.isNoteOnOrOff() || in.isPitchWheel() || in.isControllerOfType(64)
             || in.isControllerOfType(1) || in.isAllNotesOff() || in.isAllSoundOff()))return;
        auto event=in;
        event.setChannel(1);
        queue.addMessageToQueue(event);
    }
    void disconnect(){
        resetPending=true;
        keys.reset();
    }
    int collect(int slot,int frames){
        block.clear();
        queue.removeNextBlockOfMessages(block,frames);
        keys.processNextMidiBuffer(block,0,frames,true);
        int release=(resetPending||previous!=slot)?previous:-1;
        previous=slot;resetPending=false;
        return release;
    }
    void release(MidiBuffer& midi){
        midi.addEvent(MidiMessage::controllerEvent(1,64,0),0);
        for(int p=0;p<128;p++)if(held[(size_t)p])midi.addEvent(MidiMessage::noteOff(1,p),0);
        midi.addEvent(MidiMessage::allNotesOff(1),0);
        midi.addEvent(MidiMessage::pitchWheel(1,8192),0);
        held.fill(false);
    }
    void append(MidiBuffer& midi){
        for(auto event:block){
            auto m=event.getMessage();
            if(m.isNoteOnOrOff())held[(size_t)m.getNoteNumber()]=m.isNoteOn();
            midi.addEvent(m,event.samplePosition);
        }
    }
};
