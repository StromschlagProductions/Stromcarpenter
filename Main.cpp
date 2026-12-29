#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;
#include <BinaryData.h>
#include "Transition.h"
#include "Score.h"
#include "Monitor.h"
#include <array>
#include <map>
#include <cmath>

static const Colour gold (0xffffb652), mint (0xff88d5b6), ink (0xff121416), panel (0xff202427);
static File dataFile (String name)
{
    auto dir = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("StromCarpenter");
    dir.createDirectory();
    return dir.getChildFile (name);
}
struct PointGain { double t, v; };
struct Marker { double t; String label, note; };
struct Scene
{
    score::Cue cue;
    double length=30, a=2, b=28;
    std::vector<PointGain> curve {{0,0},{.18,.5},{.43,.95},{.62,.23},{.83,.34},{1,0}};
    std::vector<Marker> marks;
    float gain (double time) const
    {
        if (time<=a || time>=b) return 0;
        auto t=(time-a)/(b-a);
        for (size_t i=1;i<curve.size();++i)
            if(t<=curve[i].t){
                auto l=curve[i-1],r=curve[i];
                return (float)(l.v+(r.v-l.v)*(t-l.t)/(r.t-l.t));
            }
        return 0;
    }
};
// Native title bars hide JUCE's default corner. Keep this grip outside
// the transformed view so its mouse deltas stay in window coordinates.
class Grip final : public ResizableCornerComponent
{
public:
    explicit Grip(ResizableWindow& w):ResizableCornerComponent(&w,w.getConstrainer()) {}
    void paint(Graphics& g) override
    {
        g.setColour(isMouseOverOrDragging()?Colours::white:gold);
        for(int d:{7,13,19})
            g.drawLine(float(getWidth()-d),getHeight()-3.f,getWidth()-3.f,float(getHeight()-d),2.f);
    }
};
class ScaledView final : public Component
{
    std::unique_ptr<Component> view;
    std::unique_ptr<Grip> grip;
    const int baseW,baseH;
public:
    ScaledView(Component* child,int w,int h):view(child),baseW(w),baseH(h)
    {
        addAndMakeVisible(*view);
        setSize(w,h);
    }
    void parentHierarchyChanged() override
    {
        grip.reset();
        if(auto* w=findParentComponentOfClass<ResizableWindow>()){
            grip=std::make_unique<Grip>(*w);
            addAndMakeVisible(*grip);
            resized();
        }
    }
    void resized() override
    {
        if(getWidth()<=0||getHeight()<=0)return;
        float scale=jmin(float(getWidth())/baseW,float(getHeight())/baseH);
        view->setBounds(0,0,(int)std::ceil(getWidth()/scale),(int)std::ceil(getHeight()/scale));
        view->setTransform(AffineTransform::scale(scale));
        if(grip)grip->setBounds(getWidth()-28,getHeight()-28,28,28);
    }
};
class EditorWindow final : public DocumentWindow
{
public:
    EditorWindow (AudioProcessorEditor* e, String name) : DocumentWindow(name,ink,closeButton)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(e,true);
        setResizable(e->isResizable(),false);
        if(e->isResizable() && e->getConstrainer()!=nullptr)setConstrainer(e->getConstrainer());
        centreWithSize(getWidth(),getHeight());
        setVisible(true);
    }
    ~EditorWindow() override {setConstrainer(nullptr);}
    void closeButtonPressed() override {setVisible(false);}
};
struct Instrument
{
    std::unique_ptr<AudioPluginInstance> synth;
    std::unique_ptr<EditorWindow> editor;
    AudioBuffer<float> audio;
    MidiBuffer midi;
    score::Player player;
    int remaining=0, note=48;
    bool request=false, held=false, enabled=false;
    void prepare(double sr,int n)
    {
        if(!synth)return;
        synth->setRateAndBufferSizeDetails(sr,n);
        synth->prepareToPlay(sr,n);
        audio.setSize(jmax(2,synth->getTotalNumInputChannels(),synth->getTotalNumOutputChannels()),n);
        midi.ensureSize(16384);live.ensureSize(16384);panic=false;
        player={};held=request=false; remaining=0;
    }
    bool monitor=false,panic=false;
    MidiBuffer live;
    void render(const AudioSourceChannelInfo& out,double sr,double t,bool play,const Scene& scene,int slot)
    {
        int n=out.numSamples;
        if(!synth || n>audio.getNumSamples())return;
        AudioBuffer<float> block(audio.getArrayOfWritePointers(),audio.getNumChannels(),n);
        block.clear(); midi.clear();
        midi.addEvents(live,0,-1,0);
        if(panic){
            midi.addEvent(MidiMessage::allNotesOff(1),0);
            midi.addEvent(MidiMessage::allSoundOff(1),0);
            remaining=0;request=held=panic=false;player={};
        }
        bool scored=!scene.cue.notes.empty();
        bool audition=request || remaining>0;
        if(held && (request||(scored&&!audition))){midi.addEvent(MidiMessage::noteOff(1,note),0);held=false;}
        player.emit(midi,scene.cue,slot,scene.a,scene.b-scene.a,t,sr,n,scored&&play&&!audition);
        if(request){remaining=int(sr*1.6);request=false;}
        for(int i=0;i<n;++i){
            double time=t+i/sr;
            bool next=remaining>0 || (!scored && enabled && play && time>=scene.a && time<scene.b);
            if(next!=held){
                midi.addEvent(next?MidiMessage::noteOn(1,note,(uint8)86):MidiMessage::noteOff(1,note),i);
                held=next;
            }
            if(remaining>0)--remaining;
        }
        synth->processBlock(block,midi);
        mixOutput(out,sr,t,play,scene,audition||(!play && monitor),scored,synth->getMainBusNumOutputChannels());
    }
    void mixOutput(const AudioSourceChannelInfo& out,double sr,double t,bool play,const Scene& scene,bool audible,bool scored,int channels){
        int n=out.numSamples;
        for(int ch=0;ch<out.buffer->getNumChannels();++ch){
            auto* dst=out.buffer->getWritePointer(ch,out.startSample);
            auto* src=audio.getReadPointer(jmin(ch,jmax(0,channels-1)));
            for(int i=0;i<n;i++)
                dst[i]+=src[i]*.32f*(audible?1.f:(play && (scored||enabled)?scene.gain(t+i/sr):0.f));
        }
    }
};
struct TrackMix
{
    std::atomic<float> db{0}, peak{0};
    std::atomic<bool> mute{false},solo{false};
    SmoothedValue<float> level;
    float display=0;
    float target(bool anySolo) const
    {
        return mute || (anySolo && !solo) ? 0.f : Decibels::decibelsToGain(db.load(),-60.f);
    }
    void prepare(double sr,bool anySolo)
    {
        level.reset(sr,.01);
        level.setCurrentAndTargetValue(target(anySolo));
    }
    static void report(std::atomic<float>& meter,float value)
    {
        auto old=meter.load();
        while(old<value && !meter.compare_exchange_weak(old,value)){}
    }
    void process(AudioBuffer<float>& b,int start,int n,bool anySolo)
    {
        level.setTargetValue(target(anySolo));
        auto channels=b.getArrayOfWritePointers();
        for(int i=0;i<n;++i){
            float g=level.getNextValue();
            for(int c=0;c<b.getNumChannels();++c)channels[c][start+i]*=g;
        }
        report(peak,b.getMagnitude(start,n));
    }
};
static bool checkMix()
{
    TrackMix a,b;
    AudioBuffer<float> buf(2,512);
    for(int mask=0;mask<16;++mask){
        a.mute=(mask&1)!=0;b.mute=(mask&2)!=0;
        a.solo=(mask&4)!=0;b.solo=(mask&8)!=0;
        const bool solo=a.solo||b.solo;
        a.prepare(48000,solo);b.prepare(48000,solo);
        auto test=[&](TrackMix& m,bool active){
            for(int c=0;c<2;++c)FloatVectorOperations::fill(buf.getWritePointer(c),c?.25f:.5f,512);
            m.process(buf,0,512,solo);
            return m.peak.exchange(0)==(active?.5f:0.f)&&buf.getSample(1,511)==(active?.25f:0.f);
        };
        if(!test(a,!(mask&1)&&(mask&12)!=8)||!test(b,!(mask&2)&&(mask&12)!=4))return false;
    }
    a.mute=false;a.solo=false;a.db=-6;
    a.prepare(48000,false);
    if(std::abs(a.level.getCurrentValue()-.501187f)>.00001f)return false;
    a.db=-60;
    a.process(buf,0,512,false);
    return a.level.getCurrentValue()==0;
}
#include "Probe.h"
class Studio final : public AudioAppComponent, private Timer, public FileDragAndDropTarget
{
    AudioFormatManager formats;
    AudioThumbnailCache cache{4};
    AudioThumbnail wave{256,formats,cache};
    TimeSliceThread readerThread{"Scene"};
    std::unique_ptr<TransitionSource> reader;
    AudioTransportSource transport;
    AudioPluginFormatManager plugins;
    KnownPluginList catalog;
    std::array<Instrument,8> rack;
    CriticalSection lock;
    Scene scene;
    File sound;
    double rate=48000, zoom=1, scroll=0;
    std::atomic<double> pos{0};
    std::atomic<bool> running{false};
    bool protectRack=false;
    int samples=512, selected=-1, drag=-1;
    bool loop=false, openRack=false;
    std::map<String,std::unique_ptr<TextButton>> buttons;
    TextEditor title, instruction;
    Label info;
    std::unique_ptr<FileChooser> chooser;
    StringArray pending;
    std::unique_ptr<ChildProcess> child;
    int64 started=0;
    int failures=0;
    String currentScan;
    TrackMix tracks[2];
    Slider fader[2];
    AudioBuffer<float> musicBus;
    std::atomic<float> master[2]{};
    float outPeak[2]{};
    int clipTicks=0;
    void refreshMix()
    {
        for(int i=0;i<2;++i){
            auto& m=tracks[i];auto k=String(i);
            accent("solo"+k,m.solo);accent("mute"+k,m.mute);
            if(m.mute)buttons["mute"+k]->setColour(TextButton::buttonColourId,Colour(0xffff7569));
        }
    }
    PreviewInput previewInput;
    MidiKeyboardComponent piano{previewInput.keys,MidiKeyboardComponent::horizontalKeyboard};
    int targetSlot=-1,focusedSlot=-1;
    void selectPreview(int i){
        const ScopedLock l(lock);
        if(i==targetSlot)return;
        previewInput.disconnect();
        targetSlot=i;
        for(int k=0;k<8;k++)accent("listen"+String(k),targetSlot==k);
    }
    void updatePreview(){
        int focus=-1;
        for(int i=0;i<8;i++){
            auto& e=rack[(size_t)i].editor;
            if(e && e->isVisible() && e->isActiveWindow())focus=i;
        }
        if(focus>=0 && focus!=focusedSlot && !job)selectPreview(focus);
        focusedSlot=focus;
        for(int i=0;i<8;i++){
            auto& s=rack[(size_t)i];
            s.monitor=!job && ((openRack && targetSlot==i) || (s.editor && s.editor->isVisible()));
        }
    }
    void silence(){
        const ScopedLock l(lock);
        play(false);previewInput.disconnect();
        for(auto& s:rack)if(s.synth)s.panic=true;
    }
    void routePreview(int n){
        int slot=targetSlot;
        if(slot>=0 && (running || job || !rack[(size_t)slot].monitor))slot=-1;
        for(auto& s:rack)s.live.clear();
        int release=previewInput.collect(slot,n);
        if(release>=0)previewInput.release(rack[(size_t)release].live);
        if(slot>=0)previewInput.append(rack[(size_t)slot].live);
    }
    std::unique_ptr<probe::Worker> job;
    bool capturing=false,cancelled=false;
    int written=0,target=0;
    int64 startedCapture=0;
    void busy(bool on){
        for(auto& b:buttons)if(b.first!="compose")b.second->setEnabled(!on);
        for(auto* e:{&title,&instruction,&amount,&tempo,&moodA,&moodB})e->setEnabled(!on);
        if(!on){controls();select(selected);}
        buttons["compose"]->setButtonText(on?"Abbrechen":"Komponieren");
    }
    void beginComposition(){
        const ScopedLock l(lock);
        if(job || !gap || !reader)return;
        auto work=std::make_unique<probe::Worker>();
        work->exe=probe::locate();
        if(!work->exe.existsAsFile()){status(String(L"Bitte unter Astra-Test zuerst die Codex-CLI wählen."));return;}
        work->ms=roundToInt((scene.b-scene.a)*1000);
        if(work->ms<1000 || work->ms>120000){status("Musikbereich auf 1 bis 120 Sekunden einstellen.");return;}
        if(!deviceManager.getCurrentAudioDevice() || rate<8000){status(String(L"Bitte Audio / MIDI prüfen."));return;}
        play(false);
        work->source=sound;work->leftCut=cut;work->rightCut=resume;work->captureRate=rate;
        target=roundToInt(rate*2);written=0;
        auto ms=[&](double t){return String(roundToInt((t-scene.a)*1000));};
        auto& spec=work->assignment;
        spec="MUSIC IN 0 ms; CUT A "+ms(cut)+" ms; CUT B "+ms(cut+gap)+" ms; MUSIC OUT "+String(work->ms)+" ms. ";
        if(bars)spec+="4/4 BPM "+tempo.getText()+". ";
        spec+="Mood A: "+moodA.getText().substring(0,320)+"; mood B: "+moodB.getText().substring(0,320)+". ";
        spec+="Envelope (ms, amplitude): ";
        for(auto& p:scene.curve)spec+=ms(scene.a+p.t*(scene.b-scene.a))+","+String(p.v,2)+" ";
        for(auto& m:scene.marks)if(m.t>=scene.a&&m.t<=scene.b)
            spec+="\nMarker "+ms(m.t)+" ms: "+m.label.substring(0,80)+" "+m.note.substring(0,480);
        for(int i=0;i<8;i++){
            auto& s=rack[(size_t)i];if(!s.synth)continue;
            work->available|=1<<i;
            work->samples[(size_t)i].setSize(1,target);
            spec+="\nSlot "+String(i+1)+" test pitch "+String(s.note)+" held for 1.6 s.";
        }
        if(!work->available){status("Zuerst ein Instrument laden.");return;}
        if(spec.getNumBytesAsUTF8()>6000){status(String(L"Zu viele Marker oder zu viel Text. Bitte kürzen."));return;}
        for(auto& s:rack)if(s.synth){s.request=true;s.remaining=0;}
        job=std::move(work);capturing=true;cancelled=false;
        startedCapture=Time::getMillisecondCounter();
        busy(true);status(String(L"Klangproben aufnehmen …"));
    }
    void compose(){
        if(job){cancelled=true;job->signalThreadShouldExit();status("Abbruch ...");return;}
        if(!gap){status(String(L"Erst Hörspiel laden und Schnitt setzen."));return;}
        if(std::abs(duration()-gap)>.001){status(String(L"Neue Pause erst mit Übernehmen bestätigen."));return;}
        if(cut<.26 || scene.length-cut-gap<.26){status("Auf beiden Seiten mindestens 0,26 s Audio belassen.");return;}
        AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Astra  /  Komponieren",
            String(L"An OpenAI gehen bis zu 6 s Originalton je Schnittseite (auch bei Mute), je 2 s Klangprobe aller geladenen Instrumente, Testtonhöhen, Stimmungen, Markertexte im Musikbereich, Zeiten und Kurve. Nutzt dein Codex-Kontingent. Eine neue Komposition ersetzt die bisherige bei Erfolg."),
            "Komponieren","Abbrechen",this,ModalCallbackFunction::create([safe=Component::SafePointer<Studio>(this)](int ok){
                if(ok && safe)safe->beginComposition();
            }));
    }
    void checkComposition(){
        if(!job)return;
        const ScopedLock l(lock);
        if(capturing){
            if(rate!=job->captureRate || Time::getMillisecondCounter()-(uint32)startedCapture>8500){
                cancelled=true;status(String(L"Klangprobe fehlgeschlagen. Audiogerät prüfen."));
            }
            if(!cancelled && written<target)return;
            capturing=false;
            if(!cancelled){
                status(String(L"Astra hört die Szene und komponiert …"));
                if(job->startThread())return;
                status("Codex-Start fehlgeschlagen.");cancelled=true;
            }
        }
        if(job->isThreadRunning())return;
        job->waitForThreadToExit(-1);
        if(!cancelled){
            if(job->passed){
                scene.cue=std::move(job->answer);
                seek(scene.a);setZoom(zoom);
            }
            status(job->result.replaceCharacter('\n',' '));
        }else if(info.getText().startsWith("Abbruch"))status("Abgebrochen.");
        job.reset();busy(false);
    }
    void setupMix()
    {
        for(int i=0;i<2;++i){
            auto k=String(i);
            auto& f=fader[i];addAndMakeVisible(f);
            f.setName(i?"Musik":String(L"Hörspiel"));
            f.setSliderStyle(Slider::LinearHorizontal);
            f.setRange(-60,12,.1);f.setSkewFactorFromMidPoint(-12);
            f.setDoubleClickReturnValue(true,0);
            f.setTextBoxStyle(Slider::TextBoxRight,false,68,24);
            f.setColour(Slider::trackColourId,i?gold:mint);
            f.setColour(Slider::thumbColourId,i?gold:mint);
            f.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
            f.textFromValueFunction=[](double db){return db<=-60?String(L"−∞ dB"):(db>0?"+":"")+String(db,1)+" dB";};
            f.setValue(0,dontSendNotification);
            f.onValueChange=[this,i]{tracks[i].db=(float)fader[i].getValue();};
            button("solo"+k,"S",[this,i]{tracks[i].solo=!tracks[i].solo;refreshMix();});
            button("mute"+k,"M",[this,i]{tracks[i].mute=!tracks[i].mute;refreshMix();});
            buttons["solo"+k]->setTitle("Solo "+f.getName());
            buttons["mute"+k]->setTitle("Mute "+f.getName());
        }
        refreshMix();
    }
    void mixLayout()
    {
        for(int i=0;i<2;++i){
            int px=openRack?32+i*345:32,y=openRack?537:230+i*86;
            int w=openRack?329:194;
            fader[i].setBounds(px,y+28,w,27);
            for(auto id:{"solo","mute"}){
                auto& b=*buttons.at(String(id)+String(i));
                b.setBounds(px+w-(String(id)=="solo"?70:34),y,32,25);
                b.setVisible(true);
            }
        }
        info.setBounds(24,getHeight()-38,getWidth()-396,27);
    }
    void meterTick()
    {
        for(int i=0;i<2;++i){
            auto& m=tracks[i];
            m.display=jmax(m.display*.89f,m.peak.exchange(0));
            float peak=master[i].exchange(0);
            outPeak[i]=jmax(outPeak[i]*.89f,peak);
            if(peak>=1.f)clipTicks=45;
        }
        if(clipTicks>0)--clipTicks;
    }
    void mixPaint(Graphics& g)
    {
        auto meter=[&](int px,int y,int w,float value,Colour col){
            g.setColour(Colour(0xff0d1011));g.fillRect(px,y,w,6);
            float db=Decibels::gainToDecibels(value,-60.f);
            int lit=jlimit(0,w,roundToInt(w*(db+60.f)/60.f));
            g.setColour(db>=0?Colour(0xffff6655):db>=-6?gold:col);
            g.fillRect(px,y,lit,6);
        };
        for(int i=0;i<2;++i){
            int px=openRack?32+i*345:32,y=openRack?537:230+i*86;
            int w=openRack?329:194;
            g.setFont(FontOptions(15.f));g.setColour(i?gold:mint);
            g.drawText(i?"MUSIK":String(L"HÖRSPIEL"),px+4,y,116,25,Justification::centredLeft);
            meter(px+4,y+56,w-8,tracks[i].display,i?gold:mint);
        }
        int px=getWidth()-342,y=getHeight()-34;
        g.setColour(clipTicks?Colour(0xffff6655):Colours::silver);g.setFont(FontOptions(14.f));
        g.drawText(clipTicks?"CLIP":"OUT",px,y,42,18,Justification::centredLeft);
        for(int i=0;i<2;i++)meter(px+45,y+i*10,185,outPeak[i],mint);
        float db=Decibels::gainToDecibels(jmax(outPeak[0],outPeak[1]),-60.f);
        g.setColour(Colours::silver);
        g.drawText(db<=-60?String(L"−∞ dB"):String(db,1)+" dB",px+237,y,70,18,Justification::centredLeft);
    }
    int left() const {return 238;}
    int width() const {return getWidth()-left()-26;}
    float x(double t) const {return float(left()+width()*(t-scroll)*zoom/scene.length);}
    double seconds(float px) const {return jlimit(0.,scene.length,scroll+(px-left())*scene.length/(zoom*width()));}
    float cx(PointGain p) const {return x(scene.a+(scene.b-scene.a)*p.t);}
    void status(String s){info.setText(s,dontSendNotification);}
    void button(String id,String text,std::function<void()> fn)
    {
        auto& b=buttons[id]; b=std::make_unique<TextButton>(text);
        b->setColour(TextButton::buttonColourId,Colour(0xff303539));
        b->setColour(TextButton::textColourOffId,Colours::whitesmoke);
        b->setWantsKeyboardFocus(false);b->onClick=fn;addAndMakeVisible(*b);
    }
    void accent(String id,bool on){
        buttons[id]->setColour(TextButton::buttonColourId,on?gold:Colour(0xff303539));
        buttons[id]->setColour(TextButton::textColourOffId,on?ink:Colours::whitesmoke);
    }
    void choose(int mode)
    {
        chooser=std::make_unique<FileChooser>(mode==0?String(L"Hörspiel laden"):mode==1?"VST3-Ordner":"Szene",File(),
            mode==0?"*.wav;*.mp3;*.aiff;*.flac":mode==1?"*":"*.carpenter");
        chooser->launchAsync((mode==3?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode)
            |(mode==1?FileBrowserComponent::canSelectDirectories:FileBrowserComponent::canSelectFiles),
            [this,mode](const FileChooser& fc){
                auto f=fc.getResult();if(f==File())return;
                if(mode==0)loadSound(f);
                if(mode==1)scan(FileSearchPath(f.getFullPathName()));
                if(mode==2)loadScene(f);
                if(mode==3)saveScene(f.withFileExtension("carpenter"));
            });
    }
    void select(int i)
    {
        selected=i;
        title.setEnabled(i>=0);instruction.setEnabled(i>=0);
        title.setText(i>=0?scene.marks[(size_t)i].label:String(),false);
        instruction.setText(i>=0?scene.marks[(size_t)i].note:String(),false);
    }
    void mark(double t)
    {
        const ScopedLock l(lock);
        scene.marks.push_back({t,"Marker "+String((int)scene.marks.size()+1),{}});
        select((int)scene.marks.size()-1);
        title.grabKeyboardFocus();title.selectAll();
    }
    double sourceRate=48000, cut=0, resume=0, gap=0, preview=0;
    bool bars=false;
    TextEditor amount,tempo,moodA,moodB;
    Image logo=ImageCache::getFromMemory(BinaryData::stromschlaglogo_png,BinaryData::stromschlaglogo_pngSize);
    Font brand{FontOptions(Typeface::createSystemTypefaceFor(BinaryData::selawkb_ttf,BinaryData::selawkb_ttfSize)).withHeight(24.f)};
    double shift() const{return cut+gap-resume;}
    double original(double t) const{return t<=cut?t:(t>=cut+gap?t-shift():cut);}
    double duration() const{
        auto value=[](const TextEditor& ed){
            auto s=ed.getText().replaceCharacter(',','.');
            return s.indexOfChar('.')==s.lastIndexOfChar('.')?s.getDoubleValue():0.;
        };
        auto n=value(amount),bpm=value(tempo);
        if(!bars)return n;
        return bpm>=20 && bpm<=400 && n==std::floor(n)?n*240./bpm:0.;
    }
    void controls(){
        tempo.setEnabled(bars);
        buttons["unit"]->setButtonText(bars?"Takte 4/4":"Sekunden");
        buttons["cut"]->setButtonText(gap>0?"Schnitt weg":"Schnitt");
        buttons["apply"]->setEnabled(gap>0);
        buttons["hear"]->setEnabled(gap>0);
        accent("cut",gap==0);
    }
    void defaults(){
        cut=resume=gap=0;bars=false;amount.setText("10",false);tempo.setText("92",false);
        moodA.clear();moodB.clear();controls();
    }
    void edit(double a,double b,double seconds){
        if(!reader){status(String(L"Zuerst das Hörspiel laden."));return;}
        const double total=reader->input->getTotalLength()/sourceRate;
        if(!(seconds==0 || (seconds>=.05 && seconds<=3600))){
            status(String(L"0,05 bis 3600 Sekunden oder ganze Takte bei 20 bis 400 BPM eingeben."));return;
        }
        if(!(a>=0 && b>=a && b<=total && (seconds==0 || (a>0 && b<total)))){
            status(String(L"Bitte zwischen den Szenen in die Wellenform klicken."));return;
        }
        const ScopedLock l(lock);
        play(false);
        double before=gap?cut-scene.a:4.,after=gap?scene.b-cut-gap:8.;
        double oldA=original(scene.a),oldB=original(scene.b);
        for(auto& m:scene.marks)m.t=original(m.t);
        transport.setSource(nullptr);
        reader->leftEnd=std::llround(a*sourceRate);
        reader->rightStart=std::llround(b*sourceRate);
        reader->pause=std::llround(seconds*sourceRate);
        cut=reader->leftEnd/sourceRate;resume=reader->rightStart/sourceRate;gap=reader->pause/sourceRate;
        scene.length=reader->getTotalLength()/sourceRate;
        for(auto& m:scene.marks)if(m.t>cut)m.t=jmax(m.t,resume)+shift();
        scene.a=gap?jmax(0.,cut-before):oldA;
        scene.b=gap?jmin(scene.length,cut+gap+after):oldB;
        if(scene.b-scene.a<.04999){scene.a=0;scene.b=scene.length;}
        transport.setSource(reader.get(),65536,&readerThread,sourceRate);
        seek(gap?cut:scene.a);setZoom(zoom);controls();
        status(gap?String(L"CUT B nach rechts ziehen, um vorhandene Stille zu ersetzen. Goldene Griffe für Musik."):String(L"Original wiederhergestellt."));
    }
    void applyDuration(){
        if(duration()<.05){status(String(L"Dauer prüfen. Für Takte ganze Zahlen und 20 bis 400 BPM verwenden."));return;}
        if(gap)edit(cut,resume,duration());
        else edit(pos,pos,duration());
    }
    void transitionControls(){
        for(auto* ed:{&amount,&tempo,&moodA,&moodB})addAndMakeVisible(*ed);
        for(auto* ed:{&amount,&tempo}){
            ed->setInputRestrictions(8,"0123456789.,");
            ed->onReturnKey=[this]{applyDuration();grabKeyboardFocus();};
        }
        moodA.setTextToShowWhenEmpty("Stimmung A",Colours::silver);
        moodB.setTextToShowWhenEmpty("Stimmung B",Colours::silver);
        button("cut","Schnitt",[this]{if(gap)edit(0,0,0);else applyDuration();});
        button("unit","Sekunden",[this]{bars=!bars;controls();});
        button("apply",String(L"Übernehmen"),[this]{applyDuration();});
        button("hear",String(L"Anhören"),[this]{seek(scene.a);play(true);});
        defaults();
    }
    void seek(double t){
        const ScopedLock l(lock);pos=jlimit(0.,scene.length,t);transport.setPosition(pos);
    }
    void play(bool on){
        const ScopedLock l(lock);
        if(on && pos>=scene.length)seek(0);
        if(on && loop && (pos<scene.a || pos>=scene.b))seek(scene.a);
        running=on;buttons["play"]->setButtonText(on?"Pause":"Play");
        if(on && reader)transport.start();
    }
    bool loadSound(File f)
    {
        std::unique_ptr<AudioFormatReader> r(formats.createReaderFor(f));
        if(!r || r->lengthInSamples<r->sampleRate*.1){status("Audio konnte nicht geladen werden.");return false;}
        play(false);
        auto sr=r->sampleRate;auto duration=r->lengthInSamples/sr;
        transport.setSource(nullptr);
        sourceRate=sr;defaults();reader=std::make_unique<TransitionSource>(new AudioFormatReaderSource(r.release(),true));
        transport.setSource(reader.get(),65536,&readerThread,sr);
        sound=f;wave.setSource(new FileInputSource(f));
        const ScopedLock l(lock);
        scene=Scene{};scene.length=scene.b=duration;scene.a=0;select(-1);seek(0);zoom=1;scroll=0;
        status(f.getFileName());return true;
    }
    void saveScene(File f)
    {
        XmlElement root("Scene");
        if(!scene.cue.notes.empty()){
            root.setAttribute("cueMs",scene.cue.length);
            root.createNewChildElement("Score")->addTextElement(scene.cue.json);
        }
        root.setAttribute("cut",cut);root.setAttribute("resume",resume);root.setAttribute("gap",gap);
        root.setAttribute("bars",bars);root.setAttribute("amount",amount.getText());root.setAttribute("tempo",tempo.getText());
        root.setAttribute("moodA",moodA.getText());root.setAttribute("moodB",moodB.getText());
        root.setAttribute("file",sound.getFullPathName());root.setAttribute("a",scene.a);root.setAttribute("b",scene.b);
        for(int i=0;i<2;++i){
            root.setAttribute("db"+String(i),(double)tracks[i].db.load());
            root.setAttribute("mute"+String(i),tracks[i].mute.load());
            root.setAttribute("solo"+String(i),tracks[i].solo.load());
        }
        for(auto q:scene.curve){auto* e=root.createNewChildElement("Point");e->setAttribute("t",q.t);e->setAttribute("v",q.v);}
        for(auto m:scene.marks){auto* e=root.createNewChildElement("Marker");e->setAttribute("t",m.t);e->setAttribute("name",m.label);e->setAttribute("note",m.note);}
        status(root.writeTo(f)?String(L"Szene gespeichert · ")+f.getFileName():"Speichern fehlgeschlagen");
        saveRack();
    }
    void loadScene(File f)
    {
        auto root=parseXML(f);
        if(!root || !root->hasTagName("Scene")){status(String(L"Ungültige Szene"));return;}
        auto path=root->getStringAttribute("file");
        if(path.isNotEmpty()){
            if(!File::isAbsolutePath(path)||!loadSound(File(path)))return;
        }else{play(false);transport.setSource(nullptr);reader.reset();wave.clear();sound=File();seek(0);}
        const ScopedLock l(lock);
        if(path.isEmpty()){scene=Scene{};defaults();}
        bars=root->getBoolAttribute("bars");
        amount.setText(root->getStringAttribute("amount","10"),false);tempo.setText(root->getStringAttribute("tempo","92"),false);
        moodA.setText(root->getStringAttribute("moodA"),false);moodB.setText(root->getStringAttribute("moodB"),false);
        if(reader && root->getDoubleAttribute("gap")>0)
            edit(root->getDoubleAttribute("cut"),root->getDoubleAttribute("resume"),root->getDoubleAttribute("gap"));
        controls();
        for(int i=0;i<2;++i){
            double v=root->getDoubleAttribute("db"+String(i));
            fader[i].setValue(std::isfinite(v)?jlimit(-60.,12.,v):0.,sendNotificationSync);
            tracks[i].mute=root->getBoolAttribute("mute"+String(i));
            tracks[i].solo=root->getBoolAttribute("solo"+String(i));
        }
        refreshMix();
        double a=root->getDoubleAttribute("a"),b=root->getDoubleAttribute("b");
        if(a>=0 && b<=scene.length+.000001 && b-a>=.04999 && (!gap || (a<=cut && b>=cut+gap))){scene.a=a;scene.b=b;}
        if(auto* e=root->getChildByName("Score"))scene.cue.parse(e->getAllSubText(),root->getIntAttribute("cueMs"),255);
        std::vector<PointGain> points;
        for(auto* e:root->getChildIterator()){
            auto t=e->getDoubleAttribute("t"),v=e->getDoubleAttribute("v");
            if(e->hasTagName("Point") && t>=0 && t<=1 && v>=0 && v<=1 && (points.empty()||t>points.back().t))points.push_back({t,v});
            if(e->hasTagName("Marker") && t>=0 && t<=scene.length)scene.marks.push_back({t,e->getStringAttribute("name"),e->getStringAttribute("note")});
        }
        if(points.size()>1 && points.front().t==0 && points.back().t==1)scene.curve=points;
        zoom=1;scroll=0;select(scene.marks.empty()?-1:0);status(f.getFileName());
    }
    void scan(FileSearchPath paths)
    {
        if(child)return;
        VST3PluginFormat fmt;
        pending=fmt.searchPathsForPlugins(paths,true,false);
        pending.removeDuplicates(true);failures=0;
        if(pending.isEmpty()){status("Keine VST3-Dateien gefunden.");return;}
        nextScan();
    }
    void nextScan()
    {
        if(pending.isEmpty()){
            buttons["scan"]->setButtonText("VST3 suchen");
            if(auto xml=catalog.createXml())xml->writeTo(dataFile("plugins.xml"));
            status(String(catalog.getNumTypes())+String(L" Instrumente · ")+String(failures)+" Scanfehler");return;
        }
        buttons["scan"]->setButtonText("Scan stoppen");currentScan=pending[0];pending.remove(0);
        status(String(L"Scan · ")+File(currentScan).getFileName()+String(L" · noch ")+String(pending.size()));
        dataFile("result.xml").deleteFile();
        child=std::make_unique<ChildProcess>();started=Time::currentTimeMillis();
        if(!child->start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),"--scan",currentScan},0)){
            child.reset();pending.clear();status("Scanner konnte nicht starten.");
        }
    }
    void timerCallback() override
    {
        checkComposition();
        if(child){
            if(Time::currentTimeMillis()-started>60000)child->kill();
            if(!child->isRunning()){
                child.reset();
                if(auto xml=parseXML(dataFile("result.xml"))){
                    for(auto* e:xml->getChildIterator()){
                        PluginDescription d;if(d.loadFromXml(*e)&&d.isInstrument)catalog.addType(d);
                    }
                }else ++failures;
                nextScan();
            }
        }
        const ScopedLock l(lock);
        updatePreview();
        meterTick();
        if(!running)buttons["play"]->setButtonText("Play");
        if(running && (pos<scroll || x(pos)>getWidth()-26))scroll=jmin(pos.load(),scene.length-scene.length/zoom);
        repaint();
    }
    void eject(int i)
    {
        auto& s=rack[(size_t)i];s.editor.reset();
        std::unique_ptr<AudioPluginInstance> old;
        {const ScopedLock l(lock);old=std::move(s.synth);s.enabled=false;}
        if(targetSlot==i)selectPreview(-1);
        if(old)old->releaseResources();
        refreshSlot(i);
    }
    void refreshSlot(int i){
        auto& s=rack[(size_t)i];auto k=String(i);
        buttons["slot"+k]->setButtonText(s.synth?s.synth->getName():String(L"Instrument wählen"));
        buttons["pitch"+k]->setButtonText(MidiMessage::getMidiNoteName(s.note,true,true,3));
        accent("cue"+k,s.enabled);
    }
    bool install(int i,const PluginDescription& d,MemoryBlock state={})
    {
        String error;
        auto plugin=plugins.createPluginInstance(d,rate,samples,error);
        if(!plugin){status(String(L"Laden fehlgeschlagen · ")+error);return false;}
        plugin->disableNonMainBuses();
        if(state.getSize())plugin->setStateInformation(state.getData(),(int)state.getSize());
        eject(i);
        auto& s=rack[(size_t)i];
        {const ScopedLock l(lock);s.synth=std::move(plugin);s.prepare(rate,samples);}
        selectPreview(i);refreshSlot(i);status(d.name+" geladen");return true;
    }
    void saveRack(bool explicitSave=false)
    {
        if(protectRack && !explicitSave)return;
        XmlElement root("Rack");
        for(int i=0;i<8;i++){
            auto& s=rack[(size_t)i];if(!s.synth)continue;
            auto* e=root.createNewChildElement("Slot");e->setAttribute("i",i);e->setAttribute("note",s.note);e->setAttribute("cue",s.enabled);
            e->addChildElement(s.synth->getPluginDescription().createXml().release());
            MemoryBlock state;s.synth->getStateInformation(state);
            e->setAttribute("state",state.toBase64Encoding());
        }
        auto dest=dataFile("rack.xml");
        if(protectRack && dest.existsAsFile() && !dest.copyFileTo(dataFile("rack-backup.xml"))){
            status("Rack-Backup fehlgeschlagen");return;
        }
        if(!root.writeTo(dest)){status("Rack konnte nicht gespeichert werden.");return;}
        protectRack=false;
        if(explicitSave)status("Rack gesichert");
    }
    void restoreRack()
    {
        auto flag=dataFile("loading.flag");
        if(flag.existsAsFile()){
            protectRack=true;flag.deleteFile();status(String(L"Sicherer Start · Rack übersprungen"));return;
        }
        if(auto root=parseXML(dataFile("rack.xml"))){
            flag.replaceWithText("loading");
            for(auto* e:root->getChildIterator()){
                int i=e->getIntAttribute("i",-1);PluginDescription d;
                if(i<0||i>7||!e->getFirstChildElement()||!d.loadFromXml(*e->getFirstChildElement()))continue;
                MemoryBlock state;state.fromBase64Encoding(e->getStringAttribute("state"));
                if(install(i,d,state)){const ScopedLock l(lock);auto& s=rack[(size_t)i];s.note=jlimit(24,96,e->getIntAttribute("note",48));s.enabled=e->getBoolAttribute("cue");refreshSlot(i);}
                else protectRack=true;
            }
            flag.deleteFile();
            if(protectRack)status(String(L"Rack unvollständig · bisheriges Rack bleibt geschützt"));
        }
    }
    void menu(int i)
    {
        PopupMenu m;auto list=catalog.getTypes();
        if(list.isEmpty())m.addItem(10000,"VST3 suchen");
        for(int j=0;j<list.size();j++)m.addItem(j+1,list[j].manufacturerName+String(L" · ")+list[j].name);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(buttons["slot"+String(i)].get()),
            [safe=Component::SafePointer<Studio>(this),i,list](int id){
                if(!safe||!id)return;
                if(id==10000)safe->standardScan();else safe->install(i,list[id-1]);
            });
    }
    void standardScan(){
        if(child){pending.clear();child->kill();return;}
        VST3PluginFormat fmt;auto paths=fmt.getDefaultLocationsToSearch();
        auto local=SystemStats::getEnvironmentVariable("LOCALAPPDATA",{});
        if(local.isNotEmpty())paths.addIfNotAlreadyThere(File(local).getChildFile("Programs/Common/VST3"));
        scan(paths);
    }
    void toggleRack()
    {
        const ScopedLock l(lock);openRack=!openRack;updatePreview();accent("rack",openRack);resized();repaint();
    }
    void pitch(int i)
    {
        PopupMenu m;
        for(int n=24;n<=96;n++)m.addItem(n,MidiMessage::getMidiNoteName(n,true,true,3));
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(buttons["pitch"+String(i)].get()),
            [safe=Component::SafePointer<Studio>(this),i](int n){
                if(safe&&n){
                    const ScopedLock l(safe->lock);
                    auto& s=safe->rack[(size_t)i];
                    if(s.held||s.request){safe->status("Zuerst den Ton beenden.");return;}
                    s.note=n;safe->refreshSlot(i);
                }
            });
    }
    void setZoom(double v){zoom=jlimit(1.,128.,v);scroll=jlimit(0.,scene.length-scene.length/zoom,pos-.5*scene.length/zoom);}
public:
    Studio()
    {
        formats.registerBasicFormats();plugins.addDefaultFormats();readerThread.startThread();
        if(auto xml=parseXML(dataFile("plugins.xml")))catalog.recreateFromXml(*xml);
        setWantsKeyboardFocus(true);
        addAndMakeVisible(info);info.setColour(Label::textColourId,mint);
        addAndMakeVisible(title);addAndMakeVisible(instruction);
        title.setTextToShowWhenEmpty("Markername",Colours::grey);
        instruction.setTextToShowWhenEmpty("Musikalische Anweisung",Colours::grey);
        title.onTextChange=[this]{if(selected>=0)scene.marks[(size_t)selected].label=title.getText();};
        instruction.onTextChange=[this]{if(selected>=0)scene.marks[(size_t)selected].note=instruction.getText();};
        select(-1);
        transitionControls();
        button("compose","Komponieren",[this]{compose();});accent("compose",true);
        button("astra","Astra-Test",[this]{
            DialogWindow::LaunchOptions o;
            o.content.setOwned(new ScaledView(new probe::Panel(sound,scene.a,scene.b-shift()),660,433));
            o.escapeKeyTriggersCloseButton=true;o.dialogTitle="STROMCARPENTER  /  Codex";
            o.dialogBackgroundColour=panel;o.useNativeTitleBar=true;o.resizable=true;
            o.launchAsync()->setResizeLimits(540,370,8192,8192);
        });
        buttons["astra"]->setColour(TextButton::textColourOffId,mint);
        button("load","Audio laden",[this]{choose(0);});
        button("open",String(L"Öffnen"),[this]{choose(2);});
        button("save","Speichern",[this]{choose(3);});
        button("audio","Audio / MIDI",[this]{
            DialogWindow::LaunchOptions o;
            auto* view=new AudioDeviceSelectorComponent(deviceManager,0,0,2,2,true,false,true,false);
            o.content.setOwned(new ScaledView(view,550,570));o.dialogTitle="Windows Audio / MIDI";
            o.dialogBackgroundColour=panel;o.useNativeTitleBar=true;o.resizable=true;
            auto* dialog=o.launchAsync();
            dialog->setResizeLimits(416,328,8192,8192);
        });
        button("rack","Instrumente  /  8",[this]{toggleRack();});
        button("play","Play",[this]{play(!running);});accent("play",true);
        button("stop","Stopp",[this]{play(false);seek(loop?scene.a:0);});
        button("loop","Loop",[this]{const ScopedLock l(lock);loop=!loop;accent("loop",loop);if(loop&&running)seek(scene.a);});
        button("mark","+ Marker",[this]{mark(pos);});
        button("delete",String(L"Löschen"),[this]{if(selected>=0){scene.marks.erase(scene.marks.begin()+selected);select(-1);}});
        button("start","Start setzen",[this]{const ScopedLock l(lock);scene.a=jmin(gap?cut:scene.b-.05,pos.load());});
        button("end","Ende setzen",[this]{const ScopedLock l(lock);scene.b=jmax(gap?cut+gap:scene.a+.05,pos.load());});
        button("+","+",[this]{setZoom(zoom*2);});button("-",String(L"−"),[this]{setZoom(zoom/2);});
        addChildComponent(piano);
        piano.setAvailableRange(24,96);piano.setKeyWidth(23.f);piano.setOctaveForMiddleC(3);
        piano.setColour(MidiKeyboardComponent::keyDownOverlayColourId,gold.withAlpha(.85f));
        button("panic","Panik",[this]{silence();});
        button("scan","VST3 suchen",[this]{standardScan();});
        button("folder","+ Ordner",[this]{choose(1);});
        button("store","Rack sichern",[this]{saveRack(true);});
        for(int i=0;i<8;i++){
            auto k=String(i);
            button("listen"+k,"0"+String(i+1),[this,i]{
                if(!rack[(size_t)i].synth){menu(i);return;}
                play(false);selectPreview(i);
                status(String(L"Vorhören  ·  ")+rack[(size_t)i].synth->getName());
            });
            button("slot"+k,String(L"Instrument wählen"),[this,i]{menu(i);});
            button("pitch"+k,"C2",[this,i]{pitch(i);});
            button("editor"+k,String(L"Plugin öffnen"),[this,i]{
                auto& s=rack[(size_t)i];
                if(!s.synth)return;
                play(false);selectPreview(i);
                if(!s.editor)if(auto* e=s.synth->createEditorIfNeeded())s.editor=std::make_unique<EditorWindow>(e,s.synth->getName());
                if(s.editor){s.editor->setVisible(true);s.editor->toFront(true);}else status(String(L"Kein Plugin-Fenster verfügbar"));
            });
            button("test"+k,"Testton",[this,i]{if(!rack[(size_t)i].synth)return;selectPreview(i);const ScopedLock l(lock);rack[(size_t)i].request=true;});
            button("cue"+k,"Halteton",[this,i]{const ScopedLock l(lock);auto& s=rack[(size_t)i];if(s.synth)s.enabled=!s.enabled;refreshSlot(i);});
            button("remove"+k,"Entfernen",[this,i]{eject(i);});
            refreshSlot(i);
        }
        setupMix();
        setSize(1160,680);
        auto settings=parseXML(dataFile("device.xml"));
        previewInput.prepare(rate);
        setAudioChannels(0,2,settings.get());
        deviceManager.addMidiInputDeviceCallback({},&previewInput);
        status(deviceManager.getCurrentAudioDevice()?String(L"Hörspiel hineinziehen oder Instrumente öffnen"):String(L"Bitte Audio / MIDI wählen"));
        restoreRack();startTimerHz(30);
    }
    ~Studio() override
    {
        deviceManager.removeMidiInputDeviceCallback({},&previewInput);
        stopTimer();if(job)job->signalThreadShouldExit();if(child)child->kill();
        if(auto xml=deviceManager.createStateXml())xml->writeTo(dataFile("device.xml"));
        saveRack();shutdownAudio();transport.setSource(nullptr);readerThread.stopThread(3000);
        for(auto& s:rack)s.editor.reset();
    }
    void prepareToPlay(int n,double sr) override
    {
        const ScopedLock l(lock);rate=sr;samples=n;previewInput.prepare(sr);transport.prepareToPlay(n,sr);
        musicBus.setSize(2,jmax(8192,n));
        for(auto& t:tracks)t.prepare(sr,tracks[0].solo||tracks[1].solo);
        for(auto& s:rack)s.prepare(sr,n);
    }
    void releaseResources() override
    {
        const ScopedLock l(lock);transport.releaseResources();
        for(auto& s:rack)if(s.synth)s.synth->releaseResources();
    }
    void getNextAudioBlock(const AudioSourceChannelInfo& out) override
    {
        out.clearActiveBufferRegion();
        const ScopedTryLock l(lock);if(!l.isLocked())return;
        if(running && reader)transport.getNextAudioBlock(out);
        int n=out.numSamples,offset=out.startSample;
        const bool solo=tracks[0].solo||tracks[1].solo;
        tracks[0].process(*out.buffer,offset,n,solo);
        if(n<=musicBus.getNumSamples()){
            musicBus.clear(0,n);
            AudioSourceChannelInfo music(&musicBus,0,n);
            routePreview(n);
            for(int i=0;i<8;i++)rack[(size_t)i].render(music,rate,pos,running,scene,i);
            if(capturing){
                int take=jmin(n,target-written);
                if(take>0)for(int i=0;i<8;i++){
                    auto& s=rack[(size_t)i];
                    if(!s.synth || !(job->available&(1<<i)))continue;
                    if(n>s.audio.getNumSamples()){job->samples[(size_t)i].clear(written,take);continue;}
                    job->samples[(size_t)i].copyFrom(0,written,s.audio,0,0,take);
                }
                written+=take;musicBus.clear(0,n);
            }
            tracks[1].process(musicBus,0,n,solo);
            for(int c=0;c<jmin(2,out.buffer->getNumChannels());++c){
                out.buffer->addFrom(c,offset,musicBus,c,0,n);
                TrackMix::report(master[c],out.buffer->getMagnitude(c,offset,n));
            }
        }
        if(running){
            pos=pos.load()+out.numSamples/rate;
            if(loop && pos>=scene.b){pos=scene.a;transport.setPosition(pos);if(reader)transport.start();}
            else if(pos>=scene.length){pos=scene.length;running=false;}
        }
    }
    bool isInterestedInFileDrag(const StringArray& f) override{return !job && f.size()==1;}
    void filesDropped(const StringArray& f,int,int) override{
        if(job)return;
        File file(f[0]);if(file.hasFileExtension("carpenter"))loadScene(file);else loadSound(file);
    }
    bool keyPressed(const KeyPress& k) override
    {
        if(job)return true;
        if(k==KeyPress::spaceKey)play(!running);
        else if(k.getKeyCode()=='M')mark(pos);
        else if(k.getKeyCode()=='L')buttons["loop"]->triggerClick();
        else return false;
        return true;
    }
    void resized() override
    {
        int w=getWidth();
        for(auto& b:buttons)b.second->setVisible(false);
        auto place=[this](String id,int px,int py,int size){
            auto& b=*buttons.at(id);b.setBounds(px,py,size,34);b.setVisible(true);
        };
        place("astra",w-691,20,100);place("audio",w-583,20,105);place("open",w-470,20,79);place("save",w-383,20,92);place("rack",w-283,20,135);place("load",w-140,20,114);
        place("play",26,88,73);place("stop",107,88,73);place("loop",188,88,73);
        mixLayout();
        for(auto* ed:{&amount,&tempo,&moodA,&moodB})ed->setVisible(!openRack);
        title.setVisible(!openRack);instruction.setVisible(!openRack);
        piano.setVisible(openRack);piano.setBounds(26,472,w-52,57);
        if(openRack){
            place("panic",465,88,87);
            place("scan",w-383,88,118);place("folder",w-257,88,99);place("store",w-150,88,124);
            for(int i=0;i<8;i++){
                auto k=String(i);int y=135+i*42;place("listen"+k,26,y,42);
                place("slot"+k,75,y,w-624);place("editor"+k,w-539,y,135);place("pitch"+k,w-396,y,58);
                place("test"+k,w-330,y,85);place("cue"+k,w-237,y,101);place("remove"+k,w-128,y,102);
            }
        }else{
            place("cut",414,88,115);
            amount.setBounds(90,555,66,34);place("unit",162,555,100);tempo.setBounds(310,555,62,34);
            place("apply",380,555,114);place("hear",502,555,100);
            moodA.setBounds(618,555,186,34);moodB.setBounds(828,555,186,34);
            place("start",w-503,88,110);place("end",w-385,88,110);place("mark",w-267,88,101);
            place("-",w-112,88,39);place("+",w-65,88,39);
            place("compose",26,508,153);title.setBounds(187,508,150,35);instruction.setBounds(345,508,w-479,35);place("delete",w-126,508,100);
        }
    }
    void paint(Graphics& g) override
    {
        g.fillAll(ink);g.setColour(panel);g.fillRect(0,0,getWidth(),73);
        auto text=[&](String s,int px,int y,int w,Colour col,float size=15){
            g.setColour(col);g.setFont(FontOptions(size));g.drawText(s,px,y,w,26,Justification::centredLeft);
        };
        g.setColour(Colours::white);g.drawImageWithin(logo,20,9,55,55,RectanglePlacement::centred,true);
        g.setFont(brand);g.drawText("STROMCARPENTER",84,11,260,30,Justification::centredLeft);
        text("ANALOG HORROR SCORING SYSTEM    /    0.4.1 DEV",85,37,259,mint,11);
        text(String(pos.load(),3)+" s",280,91,144,gold,21);
        if(openRack){
            mixPaint(g);
            text(targetSlot<0?"Slot anklicken":"MIDI   0"+String(targetSlot+1),728,564,265,gold);
            text("S   Solo       M   Mute",728,537,264,Colours::silver);
            return;
        }
        g.setColour(panel);g.fillRect(26,149,getWidth()-52,340);
        text("MARKER",40,196,105,gold);mixPaint(g);
        text(String(L"INTENSITÄT"),40,413,110,gold);
        text(String(scene.a,2)+String(L" – ")+String(scene.b,2)+" s",40,445,110,Colours::silver,12);
        text("Pause",26,559,60,mint);text("BPM",270,559,40,mint);text(String(L"→"),809,559,19,mint);
        text("Musik   "+String(scene.b-scene.a,2)+" s",40,153,190,gold,17);
        if(gap)text(String(cut-scene.a,2)+" + "+String(gap,2)+" + "+String(scene.b-cut-gap,2)+" s",40,174,193,mint,13);
        g.reduceClipRegion(left(),149,width()+1,340);
        for(int i=0;i<=10;i++){
            float xx=float(left()+i*width()/10);g.setColour(Colours::white.withAlpha(.08f));g.drawVerticalLine((int)xx,149,489);
            text(String(seconds(xx),2),int(xx)+4,154,90,Colours::silver,13);
        }
        if(reader){
            auto part=[&](double start,double end,double offset){
                auto a=jmax(scroll,start),b=jmin(scroll+scene.length/zoom,end);
                if(b<=a || roundToInt(x(b))<=roundToInt(x(a)))return;
                g.setColour(mint);
                wave.drawChannels(g,{roundToInt(x(a)),233,roundToInt(x(b))-roundToInt(x(a)),95},a-offset,b-offset,1.f);
            };
            if(!gap)part(0,scene.length,0);
            else{
                part(0,cut,0);part(cut+gap,scene.length,shift());
                int l=roundToInt(x(cut)),r=roundToInt(x(cut+gap));
                g.setColour(mint.withAlpha(.12f));g.fillRect(l,225,r-l,107);
                g.setColour(mint);g.fillRect(l-2,225,4,107);g.fillRect(r-2,225,4,107);
                text("CUT A",l-48,225,47,mint,13);text("CUT B",r+5,225,47,mint,13);
                if(r-l>62)text(String(gap,2)+" s",(l+r)/2-25,268,68,mint);
                if(drag==-6 || drag==-7){
                    g.setColour(Colours::white);g.drawVerticalLine(roundToInt(x(preview)),225,332);
                }
            }
        }
        else text("WAV, MP3, FLAC oder AIFF hier ablegen",left()+20,265,width()-50,mint,19);
        g.setColour(Colours::lightgrey.withAlpha(.17f));g.fillRect(x(scene.a),232.f,x(scene.b)-x(scene.a),97.f);
        g.setColour(Colours::lightgrey.withAlpha(.65f));for(double t:{scene.a,scene.b})g.drawVerticalLine(roundToInt(x(t)),232,329);
        g.setColour(gold.withAlpha(.14f));g.fillRect(x(scene.a),337.f,x(scene.b)-x(scene.a),146.f);
        g.setColour(gold);for(auto t:{scene.a,scene.b})g.fillRect(x(t)+(t==scene.a?0.f:-10.f),337.f,10.f,46.f);
        if(x(scene.b)-x(scene.a)>160){
            text("MUSIC IN",int(x(scene.a))+14,335,70,gold,12);
            text("MUSIC OUT",int(x(scene.b))-80,335,70,gold,12);
        }
        int count=0;for(auto& s:rack)if(s.enabled)count++;
        if(!scene.cue.notes.empty()){
            for(auto& n:scene.cue.notes){
                auto at=[&](int t){return x(scene.a+(scene.b-scene.a)*t/scene.cue.length);};
                g.setColour(gold.withAlpha(.83f));g.fillRect(at(n.start),380.f-jlimit(0.f,25.f,(n.pitch-24)*.35f),jmax(1.f,at(n.end)-at(n.start)),2.f);
            }
        }else text(count?String(count)+String(L" Haltetöne"):"Halteton im Rack aktivieren",(int)x(scene.a)+16,355,jmax(0,int(x(scene.b)-x(scene.a))-32),gold);
        for(int i=0;i<(int)scene.marks.size();i++){
            auto& m=scene.marks[(size_t)i];int xx=(int)x(m.t);
            text(m.label,xx+4,193,142,i==selected?gold:Colours::white);
            g.drawVerticalLine(xx,195,331);
        }
        g.setColour(gold);Path path;path.startNewSubPath(x(scene.a),472.f);
        for(auto p:scene.curve){float xx=cx(p),y=472.f-77.f*float(p.v);path.lineTo(xx,y);g.fillEllipse(xx-4,y-4,8,8);}
        g.strokePath(path,PathStrokeType(2));g.setColour(Colours::white);g.drawVerticalLine((int)x(pos),149,489);
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& d) override{
        if(openRack)return;
        if(e.x>=left() && e.x<=left()+width() && e.y>=149 && e.y<=489 && !e.mods.isShiftDown() && std::abs(d.deltaY)>std::abs(d.deltaX)){
            double anchor=seconds(e.position.x),ratio=(e.position.x-left())/width();
            zoom=jlimit(1.,128.,zoom*std::pow(2.,2.5*d.deltaY));
            scroll=jlimit(0.,scene.length-scene.length/zoom,anchor-ratio*scene.length/zoom);repaint();return;
        }
        scroll=jlimit(0.,scene.length-scene.length/zoom,scroll-(d.deltaX+d.deltaY)*scene.length/zoom);
    }
    void mouseDown(const MouseEvent& e) override{
        if(job)return;
        grabKeyboardFocus();drag=-1;
        if(openRack||e.x<left()||e.y<149||e.y>489)return;
        auto t=seconds((float)e.x);const ScopedLock l(lock);
        if(gap && e.y>=225 && e.y<=332 && jmin(std::abs(x(cut)-e.x),std::abs(x(cut+gap)-e.x))<12){
            play(false);drag=e.x<x(cut+gap/2)?-6:-7;preview=drag==-6?cut:cut+gap;return;
        }
        if(e.y>=390){
            for(int i=1;i<(int)scene.curve.size()-1;i++){
                auto q=scene.curve[(size_t)i];
                if(std::abs(cx(q)-e.x)<8 && std::abs(472-77*q.v-e.y)<10){
                    if(e.mods.isPopupMenu())scene.curve.erase(scene.curve.begin()+i);else drag=i;
                    return;
                }
            }
            if(t<=scene.a||t>=scene.b||e.mods.isPopupMenu())return;
            double u=(t-scene.a)/(scene.b-scene.a);
            int i=1;while(i<(int)scene.curve.size() && scene.curve[(size_t)i].t<u)i++;
            if(i>=(int)scene.curve.size()||scene.curve[(size_t)i].t-u<.0001||u-scene.curve[(size_t)i-1].t<.0001)return;
            scene.curve.insert(scene.curve.begin()+i,PointGain{u,0});drag=i;
        }else if(e.y>=337 && std::abs(x(scene.a)-e.x)<13){drag=-2;return;}
        else if(e.y>=337 && std::abs(x(scene.b)-e.x)<13){drag=-3;return;}
        else if(e.y>=185&&e.y<230){
            int best=-1;float dx=122;
            for(int i=0;i<(int)scene.marks.size();i++){auto dist=e.x-x(scene.marks[(size_t)i].t);if(dist>=-4&&dist<dx){best=i;dx=dist;}}
            if(best<0)mark(t);else{select(best);seek(scene.marks[(size_t)best].t);drag=-4;markerOffset=t-pos;}
            return;
        }else drag=-5;
        mouseDrag(e);
    }
    void mouseUp(const MouseEvent&) override{
        int d=drag;drag=-1;
        if(d==-6 && preview!=cut)edit(preview,resume,gap);
        if(d==-7 && preview!=cut+gap)edit(cut,jmax(cut,preview-shift()),gap);
    }
    double markerOffset=0;
    void mouseDrag(const MouseEvent& e) override{
        const ScopedLock l(lock);double t=seconds((float)e.x);
        if(drag==-6)preview=jmin(resume,t);
        if(drag==-7)preview=jmax(cut+shift(),t);
        if(drag==-6 || drag==-7){
            double removed=drag==-6?resume-preview:preview-shift()-cut;
            status(String(L"Aus dem Original überspringen   ")+String(removed,3)+" s");
        }
        if(drag==-2)scene.a=jmin(gap?cut:scene.b-.05,t);
        if(drag==-3)scene.b=jmax(gap?cut+gap:scene.a+.05,t);
        if(drag==-4&&selected>=0)scene.marks[(size_t)selected].t=jlimit(0.,scene.length,t-markerOffset);
        if(drag==-5)seek(t);
        if(drag>0&&drag+1<(int)scene.curve.size()){
            auto i=(size_t)drag;
            scene.curve[i]={jlimit(scene.curve[i-1].t+.000001,scene.curve[i+1].t-.000001,(t-scene.a)/(scene.b-scene.a)),jlimit(0.,1.,(472-e.y)/77.)};
        }
    }
};
class App final:public JUCEApplication
{
    std::unique_ptr<DocumentWindow> window;
    struct Window:DocumentWindow{
        Window():DocumentWindow("STROMCARPENTER 0.4.1 DEV",ink,allButtons){
            setUsingNativeTitleBar(true);setResizable(true,false);setResizeLimits(780,480,16384,16384);
            setContentOwned(new ScaledView(new Studio(),1040,640),false);
            auto area=Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
            centreWithSize(jmax(780,jmin(1220,area.getWidth()-60)),
                           jmax(480,jmin(750,area.getHeight()-80)));
            auto state=dataFile("window.txt").loadFileAsString();
            if(state.isNotEmpty())restoreWindowStateFromString(state);
            setVisible(true);
        }
        void closeButtonPressed() override{JUCEApplication::getInstance()->systemRequestedQuit();}
    };
public:
    const String getApplicationName() override{return "STROMCARPENTER";}
    const String getApplicationVersion() override{return "0.4.1";}
    void initialise(const String&) override{
        auto args=getCommandLineParameterArray();
#if JUCE_WINDOWS
        if(args[0]=="--probe-mock"){setApplicationReturnValue(probe::mockServer());quit();return;}
#endif
        if(args[0]=="--selftest"){
            {
                PreviewInput preview;preview.prepare(48000);
                MidiBuffer live;
                auto note=MidiMessage::noteOn(4,57,(uint8)100);
                note.setTimeStamp(Time::getMillisecondCounterHiRes()*.001);
                preview.handleIncomingMidiMessage(nullptr,note);
                preview.keys.noteOn(1,64,.6f);
                preview.collect(2,512);preview.append(live);
                if(live.getNumEvents()!=2 || !preview.held[57] || !preview.held[64] || preview.collect(3,512)!=2){
                    setApplicationReturnValue(13);quit();return;
                }
                live.clear();preview.release(live);
                if(preview.held[57] || live.getNumEvents()!=5){setApplicationReturnValue(14);quit();return;}
                Instrument fake;Scene scene;AudioBuffer<float> bus(2,64);bus.clear();
                fake.audio.setSize(1,64);fake.audio.clear();fake.audio.setSample(0,15,.5f);
                fake.mixOutput({&bus,0,64},48000,0,false,scene,false,false,1);
                if(bus.getSample(0,15)!=0){setApplicationReturnValue(15);quit();return;}
                fake.mixOutput({&bus,0,64},48000,0,false,scene,true,false,1);
                if(std::abs(bus.getSample(1,15)-.16f)>.0001f){setApplicationReturnValue(16);quit();return;}
            }
            if(!TransitionSource::check() || !ImageCache::getFromMemory(BinaryData::stromschlaglogo_png,BinaryData::stromschlaglogo_pngSize).isValid() || Typeface::createSystemTypefaceFor(BinaryData::selawkb_ttf,BinaryData::selawkb_ttfSize)==nullptr){setApplicationReturnValue(7);quit();return;}
#if JUCE_WINDOWS
            probe::Worker test;
            test.exe=File::getSpecialLocation(File::currentExecutableFile);test.mock=true;
            test.run();
            if(!test.passed){setApplicationReturnValue(6);quit();return;}
            TemporaryFile recording(".wav");
            AudioBuffer<float> audio;probe::signal(audio);
            if(!probe::writeWave(recording.getFile(),audio)){setApplicationReturnValue(10);quit();return;}
            probe::Worker music;
            music.exe=test.exe;music.mock=true;music.source=recording.getFile();
            music.leftCut=3;music.rightCut=3;music.available=1;music.ms=10000;
            music.samples[0].makeCopyOf(audio);music.captureRate=24000;music.run();
            if(!music.passed||music.answer.notes.size()!=1){setApplicationReturnValue(11);quit();return;}
            score::Player player;MidiBuffer events;
            player.emit(events,music.answer,0,0.,10.,0.,48000,18000,true);
            if(events.getNumEvents()!=2 || events.getFirstEventTime()!=4800 || events.getLastEventTime()!=16800){
                setApplicationReturnValue(12);quit();return;
            }
#endif
            if(String(L"Plugin öffnen HÖRSPIEL ÄäÖöÜüß – ·")!=String::fromUTF8("Plugin öffnen HÖRSPIEL ÄäÖöÜüß – ·")){
                setApplicationReturnValue(3);quit();return;
            }
            auto* probe=new Component();
            ScaledView scaled(probe,1040,640);
            for(auto size:{780,1040,1331,1560,2080,3120}){
                scaled.setSize(size,roundToInt(size*640.0/1040.0));
                auto pt=probe->localPointToGlobal(Point<float>(520,320));
                auto back=probe->getLocalPoint(nullptr,pt);
                if(std::abs(probe->getTransform().mat00-size/1040.f)>.002f ||
                   std::abs(back.x-520)>.01f || std::abs(back.y-320)>.01f){
                    setApplicationReturnValue(4);quit();return;
                }
            }
            if(!checkMix()){setApplicationReturnValue(5);quit();return;}
            Scene s;VST3PluginFormat fmt;
            KnownPluginList testList;
            AudioFormatManager fm;fm.registerBasicFormats();
            auto saved=testList.createXml();
            if(!saved || fm.getNumKnownFormats()<2 || s.gain(s.a)!=0 || s.gain(s.b)!=0 ||
                std::abs(s.gain(2+26*.43)-.95f)>.001f){
                setApplicationReturnValue(2);quit();return;
            }
            setApplicationReturnValue(s.gain(0)==0&&s.gain(29)==0&&s.gain(10)>0&&fmt.getName().isNotEmpty()?0:1);quit();return;
        }
        if(args[0]=="--scan" && args.size()==2){
            VST3PluginFormat fmt;OwnedArray<PluginDescription> types;fmt.findAllTypesForFile(types,args[1]);
            XmlElement xml("Scan");for(auto* d:types)if(d->isInstrument)xml.addChildElement(d->createXml().release());
            xml.writeTo(dataFile("result.xml"));quit();return;
        }
        window=std::make_unique<Window>();
    }
    void shutdown() override{
        if(window)dataFile("window.txt").replaceWithText(window->getWindowStateAsString());
        window.reset();
    }
};
START_JUCE_APPLICATION(App)
