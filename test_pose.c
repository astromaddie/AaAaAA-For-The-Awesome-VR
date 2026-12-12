#include <math.h>
#include <assert.h>
#include <stdio.h>
#include "pose.h"

int main(void) {
    Matrix left={{{1,0,0,-.032f},{0,1,0,0},{0,0,1,0}}};
    Matrix right=left;
    right.m[0][3]=.032f;
    for(int angle=-180;angle<=180;angle++) {
        float yaw=angle*3.14159265f/180;
        float c=cosf(yaw),s=sinf(yaw);
        Matrix h={{{c,0,s,1},{0,1,0,2},{-s,0,c,3}}};
        Center center;
        assert(center_on(&center,h));
        Pose zero=pose(relative(center,h));
        assert(fabsf(zero.q.w-1)<1e-5f);
        assert(fabsf(zero.p.x)+fabsf(zero.p.y)+fabsf(zero.p.z)<1e-5f);
        Pose a=pose(compose(h,left)),b=pose(compose(h,right));
        assert(fabsf(b.p.x-a.p.x-.064f*c)<1e-5f);
        assert(fabsf(b.p.z-a.p.z+.064f*s)<1e-5f);
        assert(fabsf(2*a.q.y*a.q.w-s)<1e-5f);
        assert(fabsf(1-2*a.q.y*a.q.y-c)<1e-5f);
    }
    puts("361 yaw angles passed");
}
