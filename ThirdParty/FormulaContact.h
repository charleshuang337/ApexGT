#pragma once
// Native equivalent of the F1 contact loop. Only one 120 Hz physics tick is
// evaluated at a time. These PODs correspond to Simulation/fast-formula.js.
// The shared helpers are the same wet-surface and clamp functions used by
// the classic solver. Wheel offsets and the actual water film come from JS.
#include "WheelContact.h"
#include <string.h>

typedef struct {
    double v, angle, rate, lateral;
    double frontLoad, rearLoad, armF, armR;
    double transF, transR, frontG, rearG;
    double stiffness, throttle, brake, bias;
    double frontP, rearP, tc, absOn;
    double tcHold, tcMod, absMod, dt;
    double diffDrive, diffCoast, extra, cloud;
    double allowWear, grip, wear, span;
    double opt, peak, tyreWarm, tyreWear;
    double tread, weight, reservedA, reservedB;
    double axleNm, leftNm, rightNm, axleKW;
    double diff, deploy, slip, burn;
    double fx, fy, moment, resist;
    double spare0, spare1, spare2, spare3;
} F23Car;
typedef struct {
    double side, offset, radius, station;
    double surface, groundMu, wet, resist;
    double water, flat, damage, disc;
    double temp, wear, core, airTemp;
    double pressure, bump, bumpV, usage;
    double slip, rollSpeed, relax, kappa;
    double spin, targetPressure, inflation, rollingLoss;
    double stiffness, coreFlux, travel, load;
    double mu, rolling, contactAngle, locked;
    double fx, fy, drive, rotorWork;
    double coastWork, sideScale, cap, adhesion;
} F23Wheel;
typedef struct { F23Car car; F23Wheel corner[4]; } F23Contact;
_Static_assert(sizeof(F23Car)==56*sizeof(double), "F1 car header");
_Static_assert(sizeof(F23Wheel)==44*sizeof(double), "F1 tyre layout");
_Static_assert(sizeof(F23Contact)==232*sizeof(double), "F1 packet size");

static inline double f23_curve(const double u) {
    if(u<=1.)return 2.-u;
    const double z=w_sat((u-1.)*.43);
    return (1.-.19*z*z*(3.-2.*z))/u;
}
static inline double f23_room(const F23Wheel* t,double angle) {
    const double y=w_min(1.,fabs(angle)*t->sideScale);
    const double magnitude=y*f23_curve(y);
    return sqrt(w_max(.034,1.-magnitude*magnitude));
}
static void f23_prepare(F23Car* c,F23Wheel* t,int front){
    const double v=c->v,dt=c->dt;
    // Pressure comes from the trapped gas, which warms more slowly than the rubber.
    const double cold=front?156.:148.,trim=front?c->frontP:c->rearP;
    const double work=w_clamp(t->usage*t->usage+.5*t->slip,0.,1.8);
    const double flex=1.-.009*trim,rim=w_max(0.,t->disc-t->core)*.00117;
    const double ambient=26.-6.*c->cloud-6.*t->water;
    const double conduction=(t->temp-t->core)*.114;
    const double convection=(t->core-ambient)*(.0035+.000042*v+t->water*.0029);
    t->core=w_clamp(t->core+dt*(conduction+rim+flex*work*.146-convection),22.,166.);
    t->airTemp+=dt*((ambient+.51*(t->core-ambient)-t->airTemp)*.083+rim*.069);
    const double gauge=(cold+trim+101.325)*(t->airTemp+273.15)/293.15-101.325;
    t->pressure=t->flat?w_max(0.,(t->pressure<0.?gauge:t->pressure)*exp(-dt*10.7)):gauge;
    t->targetPressure=(cold+101.325)*(25.+.48*(c->opt-25.)+273.15)/293.15-101.325;
    const double err=w_clamp((t->pressure-t->targetPressure)/23.,-1.5,1.5);
    t->inflation=t->flat?.1:1.-w_min(.154,err*err*.057);
    t->rollingLoss=t->flat?0.:.0075*w_max(0.,-err)*(1.+.00031*v*v);
    t->stiffness=t->flat?.35:w_clamp(1.+err*.068,.88,1.11);
    t->coreFlux=-conduction*.193+.063*work*flex;

    const double axle=front?c->frontLoad:c->rearLoad;
    const double transfer=w_clamp(front?c->transF:c->transR,-.413*axle,.413*axle);
    const double phase=t->station*5.62;
    const double surface=t->surface;
    const double input=surface==1.?7.2+3.3*cos(phase):surface==3.?2.7*cos(phase*1.75)+1.18*sin(phase*.93):surface==2.?1.4*sin(phase*.65):0.;
    const double zeta=(fabs(t->bumpV)<.8?.756:.648)+(t->bumpV*input<0.?.155:0.);
    t->bumpV+=(58.*58.*(input-t->bump)-2.*zeta*58.*t->bumpV)*dt;
    t->bump+=t->bumpV*dt;
    const double pulse=w_clamp((input-t->bump)*.032+t->bumpV*.00064,-.19,.19)*w_sat(v/12.);
    t->load=w_clamp((axle*.5-t->side*transfer)*(1.+pulse),.08,axle*.98);
    const double air=(front?c->frontG:c->rearG)*9.81;
    const double motion=(air*.68+5.87*(t->load-axle*.5))/c->stiffness;
    t->travel=w_clamp(motion+t->bump,-43.,57.);
    const double excess=t->temp-c->opt,over=w_max(0.,fabs(excess)-6.);
    const double heat=1.-w_clamp(over*over*(excess>0.?.00031:.000143),0.,.33);
    const double life=1.-.145*t->wear-.26*pow(t->wear,3.);
    const double compound=t->flat?t->groundMu*c->peak*.12:t->groundMu*c->peak*life*heat*(1.-.52*t->damage);
    const double loadScale=(front?.985:1.002)*pow(w_clamp(t->load/2.45,.42,7.),-.130);
    t->mu=compound*w_aquaplaning((int)c->tread,t->water,v,t->wet)*c->grip*loadScale;
    if(!t->flat)t->mu*=t->inflation;
    t->cap=t->mu*t->load;
    t->adhesion=t->mu/loadScale;
    t->rolling=v-c->rate*t->offset;
    t->contactAngle=(front?c->angle:0.)-atan2(c->lateral+(front?c->armF:-c->armR)*c->rate,w_max(6.,t->rolling));
    t->sideScale=t->stiffness/((front?.097:.093)*pow(w_clamp(t->load/2.45,.23,6.),.063));
}

// Split the requested torque on actual rear wheel speed difference. TC reduces
// engine demand before the split. One wheel cannot spend the other's grip.
static void f23_drive(F23Car* c,F23Wheel* a,F23Wheel* b){
    const double mass=784.,ra=a->radius,rb=b->radius;
    const double leftV=a->rollSpeed<0.?a->rolling:a->rollSpeed;
    const double rightV=b->rollSpeed<0.?b->rolling:b->rollSpeed;
    const double diff=(leftV/ra-rightV/rb)*.355;
    const int power=c->throttle>0.;
    const double setting=(power?c->diffDrive:c->diffCoast)*.01;
    const double transfer=.46*setting*tanh(diff/2.85);
    const double leftShare=.5-(power?1.:-1.)*transfer,rightShare=1.-leftShare;
    double drive=c->throttle;
    if(power&&c->tc){
        // TC-only torque reserve. Neither the contact force limit nor ABS
        // changes. Remove the normal-load effect before estimating adhesion.
        const double left=a->cap*f23_room(a,a->contactAngle)*.982*(1.-.38*w_ramp(0.,.90,1.45-a->adhesion));
        const double right=b->cap*f23_room(b,b->contactAngle)*.982*(1.-.38*w_ramp(0.,.90,1.45-b->adhesion));
        const double cap=w_min(left/leftShare,right/rightShare);
        const double cut=w_sat(1.-cap/w_max(.001,drive));
        const double recent=c->tcHold;
        c->tcHold=recent+(cut-recent)*(1.-exp(-c->dt*(cut>recent?85.:24.)));
        const double reduction=w_max(cut,c->tcHold);
        drive*=1.-reduction;
        c->tcMod=w_max(c->tcMod,reduction);
    }else c->tcHold=0.;
    const double radius=2.*ra*rb/(ra+rb);
    c->axleNm=radius*drive*mass;
    c->leftNm=c->axleNm*leftShare;
    c->rightNm=c->axleNm-c->leftNm;
    c->axleKW=.001*(c->leftNm*leftV/ra+c->rightNm*rightV/rb);
    a->drive=c->leftNm/(mass*ra);b->drive=c->rightNm/(mass*rb);
    c->diff=transfer;
    c->deploy=power&&c->extra>0.?w_sat(c->extra*drive/c->throttle*mass*w_max(8.,c->v)/155000.):0.;
}
// Solve the wheel inertia equation implicitly, with the same Newton/bisection
// bracket, ordering and tolerances as Simulation/formula.js.
static void f23_contact(F23Car* c,F23Wheel* t,int front,double cs,double sn){
    const double dt=c->dt,peak=.108;
    const double speed=w_max(0.,front?t->rolling*cs+(c->lateral+c->rate*c->span*(1.-c->weight))*sn:t->rolling);
    const double ref=w_max(5.2,speed);
    const double response=1.-exp(-dt*w_max(10.,speed)*t->stiffness/(front?.42:.47));
    t->relax+=(t->contactAngle-t->relax)*response;
    const double side=w_clamp(t->relax,-1.35,1.35)*t->sideScale;
    const double heat=t->disc,fade=1.-.21*w_sat((heat-890.)/320.);
    const double braked=c->brake*(front?c->bias:100.-c->bias)*.005*fade;
    const double request=front?0.:t->drive;
    double demand=request-braked;
    if(c->absOn&&braked>0.&&speed>2.2){
        const double usable=t->cap*.979*f23_room(t,t->relax);
        if(-demand>usable){
            c->absMod=w_max(c->absMod,w_sat(1.-usable/(-demand)));
            demand=-usable;
        }
    }
    const double inertia=front?.0135:.0235;
    const double before=t->rollSpeed<0.?speed:t->rollSpeed;
    const double freeSpin=(before-speed+dt*demand/inertia)/(ref*peak);
    const double sigma=dt*w_max(0.,t->cap)/(inertia*ref*peak);
    const double sign=freeSpin<0.?-1.:1.,bound=fabs(freeSpin);
    double lo=0.,hi=bound;
    double x=bound/(1.+sigma*f23_curve(sqrt(side*side+t->kappa*t->kappa/(peak*peak))));
    for(int j=0;j<7;j++){
        const double n=sqrt(x*x+side*side),s=f23_curve(n);
        const double residual=x*(1.+sigma*s)-bound;
        if(fabs(residual)<1e-7)break;
        if(residual>0.)hi=x;else lo=x;
        double slope;
        if(n<=1.)slope=s-x*x/w_max(1e-8,n);
        else{
            const double z=w_sat((n-1.)*.43),fall=-.19*6.*.43*z*(1.-z);
            slope=s+(fall-s)*x*x/(n*n);
        }
        const double trial=x-residual/w_max(.1,1.+sigma*slope);
        x=trial>lo&&trial<hi?trial:.5*(lo+hi);
    }
    x=w_clamp(sign*x,-speed/(ref*peak),2./peak);
    const double n=sqrt(x*x+side*side),scale=f23_curve(n);
    t->fx=t->cap*x*scale;t->fy=t->cap*side*scale;
    t->kappa=x*peak;
    t->rollSpeed=w_max(0.,speed+t->kappa*ref);
    t->locked=t->rollSpeed<.07*speed&&speed>6.;
    if(!t->locked)t->spin+=t->rollSpeed*dt/t->radius;
    t->usage=w_sat(n*scale);
    t->slip=w_sat(w_max(fabs(t->kappa)-.087,(fabs(side)-.85)*.41)*1.35)*w_sat(speed/6.);
    const double service=w_clamp(request-demand,0.,braked);
    const double travel=.5*(before+t->rollSpeed);
    const double resisting=w_max(0.,(before-t->rollSpeed)*inertia/dt-t->fx);
    const double work=w_min(service,w_max(0.,resisting+request))*travel;
    if(!front){
        t->rotorWork=work;
        t->coastWork=w_max(0.,w_min(-request,resisting))*travel;
    }
    t->disc=w_clamp(heat+dt*((front?work*.525:0.)-(heat-32.)*(.023+.00131*c->v)),30.,1350.);
}

static void f23_thermal(const F23Car* c,F23Wheel* t){
    const double v=c->v,dt=c->dt;
    const double rate=w_clamp(v/46.,0.,1.6);
    const double work=t->usage*t->usage*(.7+.3*t->load/4.);
    const double stress=c->tread?1.-w_ramp(.04,c->tread==2.?.59:.26,t->water):0.;
    const double heating=(1.+stress*(c->tread==2.?1.33:.89))*(.377+work*1.07+t->slip*1.19)*rate*c->tyreWarm;
    const double ambient=27.-5.*c->cloud-5.*t->water;
    const double cooling=(t->temp-ambient)*(.0046+v*.000092)*(t->surface==2.?1.6:1.)+
        w_max(0.,t->temp-c->opt)*.047+t->water*(t->temp-17.)*.0076*rate;
    t->temp=w_clamp(t->temp+dt*(heating-cooling+t->coreFlux),25.,154.);
    if(!t->flat&&c->allowWear)t->wear=w_sat(t->wear+dt*(1.+stress*(c->tread==2.?3.:1.9))*c->tyreWear*c->wear*
        rate*(.00053+.0018*work+.0037*t->slip)*(1.+w_max(0.,t->temp-108.)*.032));
}
static void f23_solve(F23Contact* state){
    F23Car* c=&state->car;
    const double v=c->v,v2=v*v,cs=cos(c->angle),sn=sin(c->angle);
    c->fx=c->fy=c->moment=c->resist=c->slip=c->burn=0.;
    for(int i=0;i<4;i++)f23_prepare(c,&state->corner[i],i<2);
    f23_drive(c,&state->corner[2],&state->corner[3]);
    for(int i=0;i<4;i++){
        F23Wheel* t=&state->corner[i];
        const int front=i<2;
        f23_contact(c,t,front,cs,sn);
        c->slip=w_max(c->slip,t->slip);
        if(!front)c->burn=w_max(c->burn,w_sat(t->kappa-.095));
        double x=front?cs*t->fx-sn*t->fy:t->fx;
        const double y=front?sn*t->fx+cs*t->fy:t->fy;
        if(t->flat)x-=w_sat(v/4.)*(.42*t->load+.0024*v2);
        c->fx+=x;c->fy+=y;
        c->moment+=(front?c->armF:-c->armR)*y-t->offset*x;
        const double water=t->water?(.08+.00017*v*v)*t->water*.25:0.;
        c->resist+=water;
        const double drag=t->resist*(1.+v2*.00022)*.25+t->rollingLoss;
        c->resist+=drag;c->moment+=t->offset*(drag+water);
        f23_thermal(c,t);
    }
}
static JSValue formula_contact(JSContext* ctx,JSValueConst self,int argc,JSValueConst* argv){
    if(argc!=1)return JS_ThrowTypeError(ctx,"F1 contact buffer required");
    size_t bytes=0;
    uint8_t* data=JS_GetArrayBuffer(ctx,&bytes,argv[0]);
    F23Contact packet;
    if(!data||bytes!=sizeof(packet))return JS_ThrowTypeError(ctx,"F1 contact layout mismatch");
    memcpy(&packet,data,sizeof(packet));
    if(!(packet.car.dt>0.&&packet.car.dt<=.1)||
       !(packet.car.tread==0||packet.car.tread==1||packet.car.tread==2))
        return JS_ThrowTypeError(ctx,"Invalid F1 step");
    f23_solve(&packet);
    memcpy(data,&packet,sizeof(packet));
    return JS_UNDEFINED;
}
