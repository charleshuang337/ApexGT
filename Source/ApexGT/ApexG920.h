#pragma once
// Driver state belongs to a single game session, including the last button edges.
struct FApexG920 {
    struct Driver;
    Driver* Device=nullptr;
    double Retry=0,NextForce=0,Turn=0,Gas=0,Brake=0,Clutch=0;
    // Filtered DirectInput spring parameters. No device calls in the filter.
    struct FResponse {
        double Level=0,Offset=0,Updated=0;
        bool Update(double Now,double Strength,double Centre);
    } Response;
    unsigned Held=0,Pressed=0;
    bool Connected=false,Armed=false,Feedback=false,Playing=false,Panel=false;
    FApexG920()=default;
    FApexG920(const FApexG920&)=delete;
    FApexG920& operator=(const FApexG920&)=delete;
    ~FApexG920();
    void Disconnect();
    void Read(void* Window,double Now,bool Foreground=true);
    void Spring(double Now,double Strength,double Centre=0,double AxisScale=.5);
    void Decode(long X,long Y,long Rz,long Slider,unsigned Keys);
};
