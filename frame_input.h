// The first two actions are vectors. Button bits match PatchInput.cs.
#define ACTION(name) "/actions/game/in/" #name
static char *const paths[] = {
    ACTION(move), ACTION(cursor), ACTION(select), ACTION(chute), ACTION(espresso),
    ACTION(graffiti), ACTION(approve), ACTION(insult), ACTION(center),
    ACTION(start), ACTION(back), ACTION(play)
};
#undef ACTION
enum { Actions = sizeof(paths)/sizeof(paths[0]) };
static struct VR_IVRInput_FnTable *input;
static VRActiveActionSet_t gameSet;
static VRActionHandle_t handles[Actions];
static unsigned armed, polls, lastActive, seen;
IMPORT char *_fullpath(char *,const char *,unsigned);

static void initControls(void) {
    EVRInitError err=0;
    char manifest[1024];
    input=VR_GetGenericInterface("FnTable:IVRInput_010",&err);
    armed=polls=lastActive=seen=0;
    if(!input || !_fullpath(manifest,"awesome_actions.json",sizeof(manifest))) {
        LOG("Frame input unavailable %d\n",err);
        input=0;
        return;
    }
    int rc=input->SetActionManifestPath(manifest);
    if(!rc) rc=input->GetActionSetHandle("/actions/game",&gameSet.ulActionSet);
    for(unsigned i=0;i<Actions && !rc;i++)
        rc=input->GetActionHandle(paths[i],&handles[i]);
    LOG("Frame actions %s result %d\n",manifest,rc);
    if(rc) input=0;
}

static float axis(float v) {
    if(v>0.18f) return (v-0.18f)/0.82f;
    if(v< -0.18f) return (v+0.18f)/0.82f;
    return 0;
}

API int FrameRead(float *x,float *y,float *dx,float *dy,int menu) {
    if(!compositor || !input) return 0;
    unsigned active=0,pressed=0;
    int rc=input->UpdateActionState(&gameSet,sizeof(gameSet),1);
    int focus=systemVR->IsInputAvailable();
    polls++;
    if(!rc && focus) {
        for(unsigned i=0;i<Actions;i++) {
            unsigned bit=1u<<i;
            if(i<2) {
                InputAnalogActionData_t a={0};
                int e=input->GetAnalogActionData(handles[i],&a,sizeof(a),0);
                if(e || !a.bActive) continue;
                active|=bit;
                float u=axis(a.x),v=axis(a.y);
                if(!u && !v) armed|=bit;
                if(!(armed&bit) || (!u && !v)) continue;
                if(!i) { *x=u; *y=v; }
                else { *dx=u; *dy=v; }
            } else {
                InputDigitalActionData_t d={0};
                int e=input->GetDigitalActionData(handles[i],&d,sizeof(d),0);
                if(e || !d.bActive) continue;
                active|=bit;
                if(!d.bState) armed|=bit;
                if(!d.bState || !(armed&bit)) continue;
                pressed|=1u<<(i-2);
            }
            if(!(seen&bit)) {
                LOG("Frame received %s\n",paths[i]);
                seen|=bit;
            }
        }
    }
    armed&=active;
    if(polls==1 || polls==300 || lastActive!=active) {
        LOG("Frame poll %u update %d focus %d active %03x\n",polls,rc,focus,active);
        lastActive=active;
    }
    if(polls==300) {
        for(unsigned i=0;i<Actions;i++) {
            InputBindingInfo_t info={0};
            uint32_t count=0;
            int e=input->GetActionBindingInfo(handles[i],&info,sizeof(info),1,&count);
            LOG("binding %s %d count %u %s %s\n",paths[i],e,count,
                info.rchDevicePathName,info.rchInputPathName);
        }
    }
    // Start plays the selected cube or pauses a dive. RB is a second Play.
    if(menu && (pressed&512)) pressed|=128;
    if(!menu && (pressed&128)) pressed=(pressed&~128u)|256;
    return pressed&511;
}
