#pragma once
// Driver state belongs to a single game session, including the last button edges.
struct FApexG920 {
    struct Driver;
    Driver* Device=nullptr;
    double Retry=0,NextForce=0,Turn=0,Gas=0,Brake=0,Clutch=0;
    unsigned Held=0,Pressed=0;
    bool Connected=false,Armed=false,Feedback=false,Playing=false,Panel=false;
    FApexG920()=default;
    FApexG920(const FApexG920&)=delete;
    FApexG920& operator=(const FApexG920&)=delete;
    ~FApexG920();
    void Disconnect();
    void Read(void* Window,double Now,bool Foreground=true);
    void Spring(double Now,double Strength);
    void Decode(long X,long Y,long Rz,long Slider,unsigned Keys);
};
