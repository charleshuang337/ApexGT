// Desktop four-wheel force solver for the classic model. Units and integration
// order match src/physics.js. The trajectory, surface classification, assistance,
// collision envelope and drive model continue to be owned by the shared race.
#pragma once
#include <math.h>

// One reusable 96-double buffer, 32 for car quantities then four blocks of 16.
enum { VEL,STEERING,YAW_RATE,LAT_ACC,FRONT_LOAD,REAR_LOAD,FRONT_ALPHA,REAR_ALPHA,
       DRIVE,BRAKING,AWD,TRACTION_GAIN,DT,MODEL_GRIP,TYRE_OPT,TYRE_PEAK,TYRE_WARM,
       TYRE_WEAR,MODEL_WEAR,CLOUD,ALLOW_WEAR,TREAD_KIND,F_ARM,R_ARM,
       SUM_FX,SUM_FY,SUM_MOMENT,SUM_RESIST,MAX_SLIP,BURNOUT };
enum { TEMP,WEAR,SPIN,DAMAGE,FLAT,SURFACE_MU,DRAG,SURFACE_WET,GRASS,WATER,
       LOAD,MU,USAGE,SLIP,LATERAL_OFFSET,ROLLING_RADIUS };
static inline double w_max(double x,double y){return x>y?x:y;}
static inline double w_min(double x,double y){return x<y?x:y;}
static inline double w_clamp(double x,double a,double b){return w_min(b,w_max(a,x));}
static inline double w_sat(double x){return w_clamp(x,0.,1.);}
static inline double w_ramp(double a,double b,double x){
    const double u=w_sat((x-a)/(b-a));
    return u*u*(3.-2.*u);
}
static inline double w_aquaplaning(int tread,double water,double speed,double wet){
    if(!tread&&!water)return 1.;
    const double w=w_sat(water);
    const int full=tread==2,inter=tread==1;
    const double base=full?.615+.248*w_ramp(0,.65,w)-.036*w_ramp(.84,1.,w):
        inter?.77+.184*w_ramp(0,.27,w)-.386*w_ramp(.38,.98,w):
        1.-.44*w-.176*w_ramp(.32,.91,w);
    const double lift=w_ramp(full?.82:inter?.54:.32,1.,w)*w_ramp(27.,88.,speed)*(full?.07:inter?.21:.36);
    return base*(1.+w*(wet-1.))*(1.-lift);
}
static void w_solve(double* car){
    const double v=car[VEL],v2=v*v,dt=car[DT],a=cos(car[STEERING]),b=sin(car[STEERING]);
    const double rate=w_clamp(v/46.,0.,1.6);
    const int tread=(int)car[TREAD_KIND];
    double fx=0,fy=0,moment=0,resist=0,peakSlip=0,burn=0;
    for(int k=0;k<4;k++){
        double* t=car+32+16*k;
        const int front=k<2;
        const double ax=front?car[F_ARM]:-car[R_ARM],offset=t[LATERAL_OFFSET];
        const double axle=front?car[FRONT_LOAD]:car[REAR_LOAD];
        const double transfer=w_clamp(car[LAT_ACC]*.055,-.34*axle,.34*axle);
        const double load=axle*.5-transfer*((k&1)?1.:-1.);
        const double alpha=front?car[FRONT_ALPHA]:car[REAR_ALPHA];
        const double water=t[WATER],diff=t[TEMP]-car[TYRE_OPT];
        const double excess=w_max(0.,fabs(diff)-6.);
        const double heat=1.-w_clamp(excess*excess*(diff>0?.00031:.000143),0.,.33);
        const double life=1.-.145*t[WEAR]-.26*pow(t[WEAR],3.);
        const double grip=t[SURFACE_MU]*car[TYRE_PEAK]*(t[FLAT]?.12:life*heat*(1.-.52*t[DAMAGE]));
        const double mu=grip*w_aquaplaning(tread,water,v,t[SURFACE_WET])*car[MODEL_GRIP]*w_clamp(1.-.014*(load-2.45),.84,1.04);
        const double cap=mu*load;
        const double share=car[AWD]?(front?.19:.31):(front?0.:.5);
        const double longitudinal=car[DRIVE]*share-car[BRAKING]*(front?.29:.21);
        const double traction=longitudinal>0?car[TRACTION_GAIN]:1.;
        const double ratio=longitudinal/(cap*traction);
        const double corner=tanh(alpha*(front?17.:21.))*(front?.963:1.)*(1.-.14*w_sat((fabs(alpha)-.15)*2.3));
        const double drive=w_clamp(ratio,-1.,1.)*sqrt(1.-corner*corner*(front?.38:.97));
        const double norm=hypot(drive,corner),scale=cap/w_max(1.,norm);
        double x=drive*scale*traction,y=corner*scale;
        t[LOAD]=load;t[MU]=mu;t[USAGE]=w_min(1.,norm);
        t[SLIP]=w_sat(w_max(w_max((fabs(alpha)-.077)*5.4,(norm-1.)*1.55),(fabs(ratio)-1.)*.83))*w_sat(v*.16);
        peakSlip=w_max(peakSlip,t[SLIP]);
        if(!front&&ratio>1.)burn=w_max(burn,w_sat((ratio-1.)*.8));
        t[SPIN]+=(v-car[YAW_RATE]*offset)*dt/t[ROLLING_RADIUS]*(1.+w_sat(ratio-1.)*.48-w_sat(-ratio-1.)*.52);
        if(front){
            const double local=a*x-b*y;
            y=b*x+a*y;x=local;
        }
        if(t[FLAT])x-=w_sat(v/4.)*(.42*load+.0024*v2);
        fx+=x;fy+=y;moment+=ax*y-offset*x;
        if(water)resist+=(.08+.00017*v*v)*water*.25;
        resist+=t[DRAG]*(1.+v2*.00022)*.25;
        const double work=t[USAGE]*t[USAGE]*(.7+.3*load/4.);
        const double stress=tread?1.-w_ramp(.04,tread==2?.59:.26,water):0.;
        const double heating=(1.+stress*(tread==2?1.33:.89))*(.377+work*1.07+t[SLIP]*1.19)*rate*car[TYRE_WARM];
        const double ambient=27.-5.*car[CLOUD]-5.*water;
        const double cooling=(t[TEMP]-ambient)*(.0046+v*.000092)*(t[GRASS]?1.6:1.)+
            w_max(0.,t[TEMP]-car[TYRE_OPT])*.047+water*(t[TEMP]-17.)*.0076*rate;
        t[TEMP]=w_clamp(t[TEMP]+dt*(heating-cooling),25.,154.);
        if(!t[FLAT]&&car[ALLOW_WEAR]){
            t[WEAR]=w_sat(t[WEAR]+dt*(1.+stress*(tread==2?3.:1.9))*car[TYRE_WEAR]*car[MODEL_WEAR]*rate*
               (.00053+.0018*work+.0037*t[SLIP])*(1.+w_max(0.,t[TEMP]-108.)*.032));
        }
    }
    car[SUM_FX]=fx;car[SUM_FY]=fy;car[SUM_MOMENT]=moment;car[SUM_RESIST]=resist;car[MAX_SLIP]=peakSlip;car[BURNOUT]=burn;
}
static JSValue wheel_contact(JSContext* ctx,JSValueConst self,int argc,JSValueConst* argv){
    if(argc<1)return JS_ThrowTypeError(ctx,"four wheel input required");
    size_t size=0;
    double *buf=(double*)JS_GetArrayBuffer(ctx,&size,argv[0]);
    if(!buf||size!=96*sizeof(double))return JS_ThrowTypeError(ctx,"four wheel layout mismatch");
    w_solve(buf);
    return JS_UNDEFINED;
}
