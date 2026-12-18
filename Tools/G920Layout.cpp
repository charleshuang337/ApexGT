// Inspect only the layout published by the G920 driver. Does not acquire a
// device, read state, change properties, or create or play a force effect.
#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <cstdio>

struct Check {
    IDirectInput8W* input{};
    IDirectInputDevice8W* wheel{};
    bool spring{},constant{},damper{},steer{},gas{},brake{},clutch{},guide{};
    static BOOL CALLBACK device(const DIDEVICEINSTANCEW* d,void* ctx){
        auto& c=*static_cast<Check*>(ctx);
        if(d->guidProduct.Data1!=0xc262046d)return DIENUM_CONTINUE;
        if(FAILED(c.input->CreateDevice(d->guidInstance,&c.wheel,nullptr)))return DIENUM_CONTINUE;
        return DIENUM_STOP;
    }
    static BOOL CALLBACK inspect(const DIDEVICEOBJECTINSTANCEW* o,void* ctx){
        auto& c=*static_cast<Check*>(ctx);
        if(o->dwType&DIDFT_BUTTON){
            const unsigned n=DIDFT_GETINSTANCE(o->dwType);
            std::printf("button index=%u usage=%u:%u\n",n,o->wUsagePage,o->wUsage);
            if(n==10||n==11)c.guide=true;
        }else if(o->dwType&DIDFT_AXIS){
            const auto g=o->guidType;
            c.steer|=g==GUID_XAxis;c.gas|=g==GUID_YAxis;
            c.brake|=g==GUID_RzAxis;c.clutch|=g==GUID_Slider;
            std::printf("axis=%s usage=%u:%u actuator=%d\n",g==GUID_XAxis?"X":g==GUID_YAxis?"Y":g==GUID_RzAxis?"Rz":g==GUID_Slider?"Slider":"other",o->wUsagePage,o->wUsage,!!(o->dwFlags&DIDOI_FFACTUATOR));
        }
        return DIENUM_CONTINUE;
    }
    static BOOL CALLBACK effect(const DIEFFECTINFOW* o,void* ctx){
        auto& c=*static_cast<Check*>(ctx);
        c.spring|=o->guid==GUID_Spring;c.constant|=o->guid==GUID_ConstantForce;c.damper|=o->guid==GUID_Damper;
        return DIENUM_CONTINUE;
    }
    ~Check(){if(wheel)wheel->Release();if(input)input->Release();}
};
int main(){
    Check probe;
    if(FAILED(DirectInput8Create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,
                                reinterpret_cast<void**>(&probe.input),nullptr)))return 1;
    if(FAILED(probe.input->EnumDevices(DI8DEVCLASS_GAMECTRL,Check::device,&probe,DIEDFL_ATTACHEDONLY))||!probe.wheel)return 2;
    DIDEVCAPS caps{};caps.dwSize=sizeof(caps);
    if(FAILED(probe.wheel->GetCapabilities(&caps)))return 3;
    std::printf("G920 axes=%lu buttons=%lu pov=%lu forceCapable=%d\n",caps.dwAxes,caps.dwButtons,caps.dwPOVs,!!(caps.dwFlags&DIDC_FORCEFEEDBACK));
    if(FAILED(probe.wheel->EnumObjects(Check::inspect,&probe,DIDFT_BUTTON|DIDFT_AXIS)))return 4;
    const bool listed=SUCCEEDED(probe.wheel->EnumEffects(Check::effect,&probe,DIEFT_ALL));
    std::printf("mapped_axes=%d additional_button_slot=%d listed=%d spring=%d constant=%d damper=%d\n",
     probe.steer&&probe.gas&&probe.brake&&probe.clutch,probe.guide,listed,probe.spring,probe.constant,probe.damper);
}
