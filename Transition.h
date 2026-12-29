#pragma once
// The read-ahead thread only sees a fixed edit. Detach before changing it.
struct TransitionSource final : PositionableAudioSource {
    std::unique_ptr<PositionableAudioSource> input;
    int64 cursor=0, leftEnd=0, rightStart=0, pause=0;
    explicit TransitionSource(PositionableAudioSource* source):input(source){}
    void prepareToPlay(int n,double sr) override {input->prepareToPlay(n,sr);}
    void releaseResources() override {input->releaseResources();}
    void setNextReadPosition(int64 p) override {cursor=p;}
    int64 getNextReadPosition() const override {return cursor;}
    int64 getTotalLength() const override {return input->getTotalLength()-rightStart+leftEnd+pause;}
    bool isLooping() const override {return false;}
    void getNextAudioBlock(const AudioSourceChannelInfo& out) override {
        out.clearActiveBufferRegion();
        int remaining=out.numSamples;
        while(remaining>0 && cursor<getTotalLength()){
            bool first=cursor<leftEnd, silent=!first && cursor<leftEnd+pause;
            auto edge=first?leftEnd:(silent?leftEnd+pause:getTotalLength());
            int n=(int)jmin<int64>(remaining,edge-cursor);
            if(!silent){
                input->setNextReadPosition(first?cursor:cursor-leftEnd-pause+rightStart);
                input->getNextAudioBlock({out.buffer,out.startSample+out.numSamples-remaining,n});
            }
            cursor+=n;remaining-=n;
        }
    }
    static bool check(){
        AudioBuffer<float> in(1,8),out(1,14);
        for(int i=0;i<8;i++)in.setSample(0,i,float(i+1));
        TransitionSource s(new MemoryAudioSource(in,false));
        s.prepareToPlay(16,48000);s.leftEnd=3;s.rightStart=5;s.pause=4;
        s.getNextAudioBlock({&out,1,12});
        int expected[]={1,2,3,0,0,0,0,6,7,8,0,0};
        for(int i=0;i<12;i++)if(out.getSample(0,i+1)!=expected[i])return false;
        s.setNextReadPosition(6);s.getNextAudioBlock({&out,0,2});
        return s.getTotalLength()==10 && out.getSample(0,0)==0 && out.getSample(0,1)==6;
    }
};
