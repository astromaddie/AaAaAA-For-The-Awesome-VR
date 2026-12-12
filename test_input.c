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
#include "frame_input.h"

static bool focused=true;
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
    data->bActive=true;
    data->bState=!!(down&(1u<<(id-2)));
    return 0;
}
static int poll(int menu) {
    memset(result,0,sizeof(result));
    return FrameRead(result,result+1,result+2,result+3,menu);
}
int main(void) {
    struct VR_IVRInput_FnTable table={.UpdateActionState=update,
        .GetAnalogActionData=analog,.GetDigitalActionData=digital};
    input=&table;
    systemTable.IsInputAvailable=available;
    for(int i=0;i<Actions;i++) handles[i]=i;
    assert(!poll(1));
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
    for(int i=0;i<10;i++) {
        down=1u<<i;
        assert(poll(1)==(i==9?128:1<<i));
        assert(poll(0)==(i==9?0:i==7?256:1<<i));
        down=0;
        assert(!poll(0));
    }
    down=1;
    sticks[2]=1;
    focused=false;
    assert(!poll(1) && !result[2]);
    focused=true;
    assert(!poll(1) && !result[2]);
    down=0;
    sticks[2]=0;
    assert(!poll(1));
    down=1;
    sticks[2]=1;
    assert(poll(1)==1 && result[2]==1);
    puts("Frame axes, button masks, menu routing and focus rearming passed");
}
