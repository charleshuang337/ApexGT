#include "ApexG920.h"
#ifndef APEX_WHEEL_PROBE
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#else
#include <windows.h>
#endif
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include <initializer_list>
#include <cmath>
#include <algorithm>

namespace {
double UnitPedal(long Raw) {
    return Raw>=64224?0.:Raw<=1311?1.:(64224.-Raw)/62913.;
}
}
void FApexG920::Decode(long X,long Y,long Rz,long Slider,unsigned Keys) {
    const double Value=(X-32767.5)/32767.5;
    Turn=(Value>.00003||Value<-.00003)?Value:0.; // per-profile dead zone is applied in the simulator
    Gas=UnitPedal(Y);Brake=UnitPedal(Rz);Clutch=UnitPedal(Slider);
    Pressed=Connected?(Keys&~Held):0;
    Held=Keys;Connected=true;
    // Ignore startup spikes and reconnects with the accelerator already down.
    if(Gas==0. && Brake==0. && Clutch==0.)Armed=true;
}
struct FApexG920::Driver {
    IDirectInput8W* Input=nullptr;
    IDirectInputDevice8W* Wheel=nullptr;
    IDirectInputEffect* Effect=nullptr;
    DWORD Axis=DIJOFS_X;
    LONG Direction=0;
    DICONDITION Condition{};
    DIEFFECT Params{};
    static BOOL CALLBACK Find(const DIDEVICEINSTANCEW* Info,void* Context) {
        auto* Self=static_cast<Driver*>(Context);
        if(Info->guidProduct.Data1==0xc262046d &&
           SUCCEEDED(Self->Input->CreateDevice(Info->guidInstance,&Self->Wheel,nullptr)))
            return DIENUM_STOP;
        return DIENUM_CONTINUE;
    }
    bool Open(HWND Window,bool Foreground) {
        if(FAILED(DirectInput8Create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,
            reinterpret_cast<void**>(&Input),nullptr)))return false;
        Input->EnumDevices(DI8DEVCLASS_GAMECTRL,Find,this,DIEDFL_ATTACHEDONLY);
        if(!Wheel||FAILED(Wheel->SetDataFormat(&c_dfDIJoystick2)))return false;
        DWORD Flags=Foreground?DISCL_FOREGROUND:DISCL_BACKGROUND;
        bool Exclusive=Foreground&&SUCCEEDED(Wheel->SetCooperativeLevel(Window,Flags|DISCL_EXCLUSIVE));
        if(!Exclusive&&FAILED(Wheel->SetCooperativeLevel(Window,Flags|DISCL_NONEXCLUSIVE)))return false;
        for(DWORD Offset:{DWORD(DIJOFS_X),DWORD(DIJOFS_Y),DWORD(DIJOFS_RZ),DWORD(DIJOFS_SLIDER(0))}){
            DIPROPRANGE Range={{sizeof(DIPROPRANGE),sizeof(DIPROPHEADER),Offset,DIPH_BYOFFSET},0,65535};
            if(FAILED(Wheel->SetProperty(DIPROP_RANGE,&Range.diph)))return false;
        }
        if(FAILED(Wheel->Acquire())){
            if(!Exclusive)return false;
            Exclusive=false;
            if(FAILED(Wheel->SetCooperativeLevel(Window,Flags|DISCL_NONEXCLUSIVE))||FAILED(Wheel->Acquire()))return false;
        }
        if(Exclusive){
            Params.dwSize=sizeof(Params);
            Params.dwFlags=DIEFF_CARTESIAN|DIEFF_OBJECTOFFSETS;
            Params.dwDuration=150000; // microseconds, expires even if the game stalls
            Params.dwGain=DI_FFNOMINALMAX;
            Params.dwTriggerButton=DIEB_NOTRIGGER;
            Params.cAxes=1;Params.rgdwAxes=&Axis;Params.rglDirection=&Direction;
            Params.cbTypeSpecificParams=sizeof(Condition);
            Params.lpvTypeSpecificParams=&Condition;
            Condition.dwPositiveSaturation=Condition.dwNegativeSaturation=1800;
            Condition.lPositiveCoefficient=Condition.lNegativeCoefficient=1000;
            Wheel->CreateEffect(GUID_Spring,&Params,&Effect,nullptr);
        }
        return true;
    }
    ~Driver(){
        if(Effect){Effect->Stop();Effect->Release();}
        if(Wheel){Wheel->Unacquire();Wheel->Release();}
        if(Input)Input->Release();
    }
};
void FApexG920::Disconnect(){
    delete Device;Device=nullptr;Response={};NextForce=0;
    Held=Pressed=0;Gas=Brake=Clutch=Turn=0;
    Connected=Armed=Feedback=Playing=false;
}
FApexG920::~FApexG920(){Disconnect();}
void FApexG920::Read(void* Window,double Now,bool Foreground){
    if(!Device){
        if(Now<Retry)return;
        Retry=Now+2.;
        Device=new Driver;
        if(!Device->Open(static_cast<HWND>(Window),Foreground)){Disconnect();return;}
        Feedback=Device->Effect!=nullptr;
    }
    DIJOYSTATE2 State{};
    if(FAILED(Device->Wheel->Poll())||FAILED(Device->Wheel->GetDeviceState(sizeof(State),&State))){
        Disconnect();Retry=Now+.5;return;
    }
    unsigned Keys=0;
    for(int K=0;K<12;K++)if(State.rgbButtons[K]&128)Keys|=1u<<K;
    if(LOWORD(State.rgdwPOV[0])!=0xffff)Keys|=1u<<(12+((State.rgdwPOV[0]+4500)/9000)%4);
    Decode(State.lX,State.lY,State.lRz,State.rglSlider[0],Keys);
}
bool FApexG920::FResponse::Update(double Now,double Strength,double Centre){
    if(!std::isfinite(Now)||!std::isfinite(Strength)||!std::isfinite(Centre)||!(Strength>0)){
        *this={};return false;
    }
    if(Now-Updated>.15||Now<Updated){Level=0;Offset=0;}
    const double Dt=Updated>0?std::clamp(Now-Updated,0.,.034):.011;
    Updated=Now;
    // Let the steering unload more quickly than it builds up. Keep the
    // original effect's saturation and independent hardware expiry.
    Level+=(std::clamp(Strength,0.,1.)-Level)*(1.-std::exp(-Dt/(Strength<Level?.023:.057)));
    Offset+=(std::clamp(Centre,-.035,.035)-Offset)*(1.-std::exp(-Dt/.016));
    return true;
}
void FApexG920::Spring(double Now,double Strength,double Centre,double AxisScale){
    if(!Device||!Feedback||!Device->Effect)return;
    if(!Response.Update(Now,Armed&&std::isfinite(AxisScale)?Strength:0.,Centre)){
        if(Playing)Device->Effect->Stop();
        Playing=false;NextForce=0;return;
    }
    if(Now<NextForce)return;
    NextForce=Now+.010;
    auto& C=Device->Condition;
    C.lPositiveCoefficient=C.lNegativeCoefficient=long(Response.Level*std::clamp(AxisScale,.5,.9)*10000.);
    C.lOffset=long(Response.Offset*10000.);
    Playing=SUCCEEDED(Device->Effect->SetParameters(&Device->Params,DIEP_TYPESPECIFICPARAMS|DIEP_START));
    if(!Playing){Device->Effect->Stop();Feedback=false;Response={};}
}
#ifndef APEX_WHEEL_PROBE
#include "Windows/HideWindowsPlatformTypes.h"
#endif
