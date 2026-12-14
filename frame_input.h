// The first two actions are vectors. Translate button bits to PatchInput.cs below.
#define ACTION(name) "/actions/game/in/" #name
static char *const paths[] = {
    ACTION(move), ACTION(cursor), ACTION(select), ACTION(chute), ACTION(espresso),
    ACTION(graffiti), ACTION(approve), ACTION(insult), ACTION(back),
    ACTION(start), ACTION(play)
};
#undef ACTION
enum { Actions = sizeof(paths)/sizeof(paths[0]) };
static struct VR_IVRInput_FnTable *input;
static VRActiveActionSet_t gameSet;
static VRActionHandle_t handles[Actions];
static char *const outputs[]={"/actions/game/out/left","/actions/game/out/right"};
static VRActionHandle_t aim,buzz[2];
enum { Dive, MainMenu, Paused, Results };
enum { Chute=2, View=64, Start=128, Play=256 };
enum { Reset=64, PlaySelected=128, Back=256 };
enum { ViewActive=View<<2, ChuteActive=Chute<<2 };
enum { Idle, Timing, Consumed };
static int viewState,padArmed;
static unsigned viewStart;
static int canAim, usingStick;
static unsigned armed, polls, lastActive, seen;
IMPORT char *_fullpath(char *,const char *,unsigned);

static void initControls(void) {
    EVRInitError err=0;
    char manifest[1024];
    input=VR_GetGenericInterface("FnTable:IVRInput_010",&err);
    aim=canAim=usingStick=0;
    viewState=Idle;
    padArmed=0;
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
    for(unsigned i=0;i<2 && !rc;i++)
        rc=input->GetActionHandle(outputs[i],&buzz[i]);
    LOG("Frame actions %s result %d\n",manifest,rc);
    if(rc) input=0;
    else if(input->GetActionHandle("/actions/game/in/aim",&aim)) aim=0;
}

static float axis(float v) {
    if(v>0.18f) return (v-0.18f)/0.82f;
    if(v< -0.18f) return (v+0.18f)/0.82f;
    return 0;
}

// The Windows CRT clock counts elapsed milliseconds, even with Unity paused.
static unsigned viewButton(int down,unsigned now) {
    unsigned result=0;
    if(viewState==Idle && down) {
        viewStart=now;
        viewState=Timing;
    }
    if(viewState==Timing) {
        if(now-viewStart>=1000) {
            viewState=Consumed;
            result=Reset;
            for(unsigned i=0;i<2;i++) {
                int err=input->TriggerHapticVibrationAction(buzz[i],0,.080f,150,.6f,0);
                LOG("Frame recentre %s result %d\n",outputs[i],err);
            }
        } else if(!down) result=Back;
    }
    if(!down) viewState=Idle;
    return result;
}

static void logBinding(const char *path,VRActionHandle_t handle) {
    InputBindingInfo_t info={0};
    uint32_t count=0;
    int e=input->GetActionBindingInfo(handle,&info,sizeof(info),1,&count);
    LOG("binding %s %d count %u %s %s\n",path,e,count,
        info.rchDevicePathName,info.rchInputPathName);
}

API int FrameRead(float *x,float *y,float *dx,float *dy,int context,int padBack,int padB) {
    canAim=usingStick=0;
    if(!compositor || !input) {
        viewState=Idle;
        armed=padArmed=0;
        return (padBack?Back:0) | (padB?Chute:0);
    }
    unsigned active=0,pressed=0;
    int rc=input->UpdateActionState(&gameSet,sizeof(gameSet),1);
    int focus=systemVR->IsInputAvailable();
    polls++;
    if(!rc && focus) {
        canAim=aim!=0;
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
                else { usingStick=1; *dx=u; *dy=v; }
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
    unsigned lostView=(lastActive & ~active) & ViewActive;
    if(polls==1 || polls==300 || lastActive!=active) {
        LOG("Frame poll %u update %d focus %d active %03x\n",polls,rc,focus,active);
        lastActive=active;
    }
    if(polls==300) {
        for(unsigned i=0;i<Actions;i++) logBinding(paths[i],handles[i]);
        logBinding("/actions/game/in/aim",aim);
        for(unsigned i=0;i<2;i++) logBinding(outputs[i],buzz[i]);
    }
    unsigned result=pressed & ~(View|Start|Play);
    if(!rc && focus && padB) result|=Chute;
    // Steam can expose the same button through InControl. Merge the two
    // before timing, and cancel a pending press if its binding disappears.
    if(rc || !focus || lostView)
        padArmed=0;
    else if(!padBack) padArmed=1;
    if(padArmed && (!(active & ViewActive) || (armed & ViewActive)))
        result|=viewButton((pressed&View) || padBack,(unsigned)clock());
    else viewState=Idle;
    // On the VR results screen Parachute means Select Another.
    if(context==Results && (result&Back)) result=(result&~Back)|Chute;
    if((context==MainMenu || context==Paused) && (result&Chute)) {
        result=(result&~Chute)|Back;
        armed&=~ChuteActive; // Don't deploy on the first frame after resuming.
    }
    if(context==MainMenu && (pressed&(Start|Play))) result|=PlaySelected;
    if(context!=MainMenu && (pressed&Start)) result|=Back;
    return result;
}

// Called after FrameRead, only while the game shows its menu cursor.
// Return 2 for a deliberate stick override, 0 for unavailable tracking.
API int FrameAim(Vec *origin,Vec *direction) {
    if(usingStick) return 2;
    if(!canAim || !input || !valid || recenter) return 0;
    InputPoseActionData_t data={0};
    int err=input->GetPoseActionDataForNextFrame(aim,ETrackingUniverseOrigin_TrackingUniverseSeated,
                                                &data,sizeof(data),0);
    int ok=!err && data.bActive && data.pose.bPoseIsValid && data.pose.bDeviceIsConnected;
    if(polls==1 || polls==300)
        LOG("Frame aim error %d active %d valid %d\n",err,data.bActive,ok);
    if(!ok) return 0;
    Matrix hand=relative(center,matrix(data.pose.mDeviceToAbsoluteTracking));
    // SteamVR points down -Z. Unity reflects the tracking space across XY.
    *origin=(Vec){hand.m[0][3],hand.m[1][3],-hand.m[2][3]};
    *direction=(Vec){-hand.m[0][2],-hand.m[1][2],hand.m[2][2]};
    return 1;
}
