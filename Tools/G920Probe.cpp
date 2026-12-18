#include "../Source/ApexGT/ApexG920.h"
#include <windows.h>
#include <cstdio>
#include <cassert>
#include <cstdlib>
int main(int argc,char** argv){
    FApexG920 W;
    W.Decode(32767,0,65535,65535,1);
    assert(!W.Armed&&!W.Pressed&&W.Turn==0&&W.Gas==1);
    W.Decode(0,65535,65535,65535,0);
    assert(W.Armed&&W.Turn==-1&&W.Gas==0);
    W.Decode(65535,65535,0,32768,16);
    assert(W.Turn==1&&W.Brake==1&&W.Clutch>.49&&W.Clutch<.51&&W.Pressed==16);
    W.Decode(32768,65535,65535,0,16);
    assert(!W.Pressed&&W.Clutch==1&&W.Brake==0);
    W.Decode(32768,65535,65535,65535,1024);
    assert(W.Pressed==1024&&W.Held==1024);
    W.Decode(32768,65535,65535,65535,1024);
    assert(!W.Pressed);
    auto& F=W.Response;
    for(int k=0;k<113;k++)assert(F.Update(2.+k/120.,2.,-1.)&&F.Level<=1&&F.Offset>=-.035);
    assert(F.Level>.98&&F.Offset<-.034);
    for(int k=0;k<9;k++)assert(F.Update(2.+(113+k)/120.,.1,0.));
    assert(F.Level<.16&&F.Level>.1);
    assert(!F.Update(4,0.,.2)&&!F.Level&&!F.Offset);
    assert(F.Update(4.1,1.,.5)&&F.Level<.21);
    W.Disconnect();
    assert(!W.Response.Level&&!W.Response.Offset);
    assert(!W.Connected&&!W.Armed&&!W.Held&&!W.Clutch);
    puts("G920 synthetic axes, arm, Guide, force response, filter bounds and disconnect OK");
    const int Seconds=argc>1?atoi(argv[1]):1;
    if(!Seconds)return 0;
    double Left=0,Right=0,Gas=0,Brake=0,Clutch=0;
    unsigned Keys=0;
    for(int i=0;i<Seconds*50;i++){
        W.Read(nullptr,i*.02,false);
        if(!W.Connected){puts("DirectInput G920 unavailable");return 2;}
        if(W.Armed){
            if(W.Turn<Left)Left=W.Turn;
            if(W.Turn>Right)Right=W.Turn;
            if(W.Gas>Gas)Gas=W.Gas;
            if(W.Brake>Brake)Brake=W.Brake;
            if(W.Clutch>Clutch)Clutch=W.Clutch;
            Keys|=W.Held;
        }
        if(i%100==0)printf("armed=%d wheel=%+.3f gas=%.3f brake=%.3f clutch=%.3f keys=%04x\n",W.Armed,W.Turn,W.Gas,W.Brake,W.Clutch,W.Held);
        Sleep(20);
    }
    printf("ranges L %.3f R %.3f gas %.3f brake %.3f clutch %.3f buttons %04x\n",Left,Right,Gas,Brake,Clutch,Keys);
}
