// Exercise the production poll against controlled SteamVR samples.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "openvr_capi.h"
#define API
#define IMPORT
void *VR_GetGenericInterface(const char *,EVRInitError *);
#define LOG(...) ((void)0)
static struct VR_IVRSystem_FnTable systemTable,*systemVR=&systemTable;
static int compositor=1;
#include <math.h>
#include "pose.h"
static Center center={{1,2,3},1,0};
static int valid=1,recenter;
static Matrix matrix(HmdMatrix34_t raw) {
    Matrix m;
    memcpy(&m,&raw,sizeof(m));
    return m;
}
static unsigned now;
#define clock() now
#include "frame_input.h"
static int padBack, padB, pulses[2];
static EVRInputError vibrate(VRActionHandle_t id,float start,float duration,
                            float frequency,float amplitude,VRInputValueHandle_t device) {
    assert((id==30 || id==31) && !start && !device);
    assert(duration==.080f && amplitude==.6f && frequency>0);
    pulses[id-30]++;
    return 0;
}
static bool tracked=true;
static EVRInputError getAim(VRActionHandle_t id,ETrackingUniverseOrigin space,
                             InputPoseActionData_t *p,uint32_t size,VRInputValueHandle_t device) {
    assert(id==22 && space==ETrackingUniverseOrigin_TrackingUniverseSeated);
    assert(size==sizeof(*p) && !device);
    p->bActive=p->pose.bDeviceIsConnected=true;
    p->pose.bPoseIsValid=tracked;
    p->pose.mDeviceToAbsoluteTracking=(HmdMatrix34_t){{{1,0,0,2},{0,1,0,4},{0,0,1,0}}};
    return 0;
}

static bool focused=true,viewActive=true;
static unsigned down;
static float sticks[4],result[4];
static bool available(void) { return focused; }
static EVRInputError update(VRActiveActionSet_t *set,uint32_t size,uint32_t n) {
    assert(set==&gameSet && size==sizeof(gameSet) && n==1);
    return 0;
}
static EVRInputError analog(VRActionHandle_t id,InputAnalogActionData_t *data,
                            uint32_t size,VRInputValueHandle_t device) {
    assert(id<2 && size==sizeof(*data) && !device);
    data->bActive=true;
    data->x=sticks[2*id];
    data->y=sticks[2*id+1];
    return 0;
}
static EVRInputError digital(VRActionHandle_t id,InputDigitalActionData_t *data,
                             uint32_t size,VRInputValueHandle_t device) {
    assert(id>=2 && id<Actions && size==sizeof(*data) && !device);
    data->bActive=id!=8 || viewActive;
    data->bState=!!(down&(1u<<(id-2)));
    return 0;
}
static int poll(int context) {
    memset(result,0,sizeof(result));
    return FrameRead(result,result+1,result+2,result+3,context,padBack,padB);
}
int main(void) {
    struct VR_IVRInput_FnTable table={.UpdateActionState=update,
        .GetAnalogActionData=analog,.GetDigitalActionData=digital};
    table.GetPoseActionDataForNextFrame=getAim;
    table.TriggerHapticVibrationAction=vibrate;
    buzz[0]=30; buzz[1]=31;
    aim=22;
    Vec o,d;
    input=&table;
    systemTable.IsInputAvailable=available;
    for(int i=0;i<Actions;i++) handles[i]=i;
    assert(Actions==11);
    assert(!strcmp(paths[3],"/actions/game/in/chute"));
    assert(!strcmp(paths[8],"/actions/game/in/back"));
    assert(!strcmp(paths[9],"/actions/game/in/start"));
    assert(!strcmp(paths[10],"/actions/game/in/play"));
    assert(!poll(1));
    assert(FrameAim(&o,&d)==1 && o.x==1 && o.y==2 && o.z==3 && d.z==1);
    center.c=0; center.s=1;
    assert(FrameAim(&o,&d)==1 && o.x==3 && o.z==-1 && d.x==1 && d.z==0);
    tracked=false;
    assert(!FrameAim(&o,&d));
    tracked=true;
    for(int i=0;i<4;i++) {
        for(int sign=-1;sign<=1;sign+=2) {
            sticks[i]=sign;
            assert(!poll(1));
            for(int j=0;j<4;j++) assert(result[j]==(j==i?sign:0));
            sticks[i]=sign*.15f;
            assert(!poll(1) && !result[i]);
        }
        sticks[i]=0;
    }
    for(int i=0;i<Actions-2;i++) {
        down=1u<<i;
        if(down==View) continue;
        assert(poll(MainMenu)==(down==Play?128:down==Chute?256:1<<i));
        if(down==Chute) {
            assert(!poll(Dive));
            down=0;
            assert(!poll(Dive));
            down=Chute;
        }
        assert(poll(Dive)==(down==Play?0:down==Start?256:1<<i));
        down=0;
        assert(!poll(Dive));
    }
    padB=1;
    assert(poll(Paused)==256 && poll(MainMenu)==256 && poll(Dive)==2);
    padB=0;
    assert(!poll(Paused));
    down=Chute;
    assert(poll(Paused)==256 && !poll(Dive));
    down=0;
    assert(!poll(Results));
    down=Chute;
    assert(poll(Results)==2);
    down=0;
    assert(!poll(MainMenu));

    padBack=1;
    assert(!poll(MainMenu));
    padBack=0;
    assert(poll(MainMenu)==256);
    down=View;
    assert(!poll(MainMenu));
    now+=999;
    down=0;
    assert(poll(MainMenu)==256 && !poll(MainMenu));
    assert(!pulses[0] && !pulses[1]);

    down=View;
    padBack=1;
    assert(!poll(MainMenu));
    now+=999;
    assert(!poll(MainMenu));
    now++;
    assert(poll(MainMenu)==64);
    now+=2000;
    assert(!poll(MainMenu));
    down=0;
    assert(!poll(MainMenu));
    padBack=0;
    assert(!poll(MainMenu));
    assert(pulses[0]==1 && pulses[1]==1);

    down=View;
    assert(!poll(Dive));
    now+=500;
    focused=false;
    assert(!poll(Dive));
    now+=600;
    focused=true;
    assert(!poll(Dive));
    down=0;
    assert(!poll(Dive));
    down=View;
    assert(!poll(Dive));
    down=0;
    assert(poll(Dive)==256 && !poll(Dive));
    assert(pulses[0]==1 && pulses[1]==1);

    down=View;
    assert(!poll(MainMenu));
    viewActive=false;
    now+=500;
    assert(!poll(MainMenu));
    viewActive=true;
    now+=600;
    assert(!poll(MainMenu));
    down=0;
    assert(!poll(MainMenu));

    // Release can be the first sample at or beyond the threshold.
    down=View;
    assert(!poll(Paused));
    now+=1000;
    down=0;
    assert(poll(Paused)==64 && !poll(Paused));
    assert(pulses[0]==2 && pulses[1]==2);
    down=View;
    assert(!poll(Results));
    down=0;
    assert(poll(Results)==2);
    down=1;
    sticks[2]=1;
    focused=false;
    assert(!poll(1) && !result[2]);
    assert(!FrameAim(&o,&d));
    focused=true;
    assert(!poll(1) && !result[2]);
    down=0;
    sticks[2]=0;
    assert(!poll(1));
    down=1;
    sticks[2]=1;
    assert(poll(1)==1 && result[2]==1);
    assert(FrameAim(&o,&d)==2);
    puts("Frame axes, button masks, menu routing, View timing, both haptics and focus rearming passed");
}
