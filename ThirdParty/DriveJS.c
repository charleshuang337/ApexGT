#include "DriveJS.h"
#include "quickjs.h"
#include "WheelContact.h"
#include "FormulaContact.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

struct DriveVM {
    JSRuntime* rt;
    JSContext* ctx;
    JSValue advance;
    const char* result;
    char error[4096];
};
// Water is a normalized volume per asphalt cell, integrated at 4 Hz. Arithmetic is
// double precision until the write to the same Float32 grid that the tyres sample.
static JSValue water_step(JSContext* ctx, JSValueConst self, int argc, JSValueConst* argv){
    if(argc<5)return JS_ThrowTypeError(ctx,"water step arguments");
    size_t n=0,a=0,b=0;
    float* field=(float*)JS_GetArrayBuffer(ctx,&n,argv[0]);
    const float* flow=(const float*)JS_GetArrayBuffer(ctx,&a,argv[1]);
    const float* groove=(const float*)JS_GetArrayBuffer(ctx,&b,argv[2]);
    double dt,r;
    if(!field||!flow||!groove||n!=a||n!=b||n%sizeof(float)||JS_ToFloat64(ctx,&dt,argv[3])||JS_ToFloat64(ctx,&r,argv[4]))
        return JS_ThrowTypeError(ctx,"incompatible water buffers");
    for(size_t i=0;i<n/sizeof(float);++i){
        const double w=field[i],g=groove[i];
        const double runoff=w*(.011*flow[i]+.007*g);
        const double evaporation=(1.-r)*(.0024+.0105*g*(1.-r));
        const double next=w+dt*(r*.046*(1.-.36*w)-runoff-evaporation);
        field[i]=(float)(next<0?0:next>1?1:next);
    }
    return JS_UNDEFINED;
}
int drive_load_plans(DriveVM* vm,const unsigned char* data,int length){
    if(!vm||!data||length<=0)return 0;
    JSContext* ctx=vm->ctx;
    JSValue bytes=JS_NewArrayBufferCopy(ctx,data,(size_t)length);
    if(JS_IsException(bytes))return 0;
    JSValue global=JS_GetGlobalObject(ctx);
    const int ok=JS_SetPropertyStr(ctx,global,"apexSpeedData",bytes);
    JS_FreeValue(ctx,global);
    return ok>0;
}
DriveVM* drive_create(void) {
    DriveVM* vm = calloc(1, sizeof(DriveVM));
    if (!vm) return NULL;
    vm->rt = JS_NewRuntime();
    JS_SetMemoryLimit(vm->rt, 384u << 20);
    JS_SetMaxStackSize(vm->rt, 1024u << 10);
    vm->ctx = JS_NewContext(vm->rt);
    JSValue global=JS_GetGlobalObject(vm->ctx);
    JS_SetPropertyStr(vm->ctx,global,"apexFormula",JS_NewCFunction(vm->ctx,formula_contact,"apexFormula",1));
    JS_SetPropertyStr(vm->ctx,global,"apexContact",JS_NewCFunction(vm->ctx,wheel_contact,"apexContact",1));
    JS_SetPropertyStr(vm->ctx,global,"apexWaterStep",JS_NewCFunction(vm->ctx,water_step,"apexWaterStep",5));
    JS_FreeValue(vm->ctx,global);
    vm->advance = JS_UNDEFINED;
    return vm;
}
static int store_value(DriveVM* vm, JSValue value, const char** result) {
    JSContext* ctx = vm->ctx;
    if (vm->result) { JS_FreeCString(ctx, vm->result); vm->result = NULL; }
    if (JS_IsException(value)) {
        JSValue ex=JS_GetException(ctx), trace=JS_GetPropertyStr(ctx, ex, "stack");
        const char *reason=JS_ToCString(ctx,ex), *stack=JS_ToCString(ctx,trace);
        snprintf(vm->error, sizeof vm->error, "%s\n%s", reason?reason:"JS failure", stack?stack:"");
        JS_FreeCString(ctx,reason); JS_FreeCString(ctx,stack); JS_FreeValue(ctx,ex); JS_FreeValue(ctx,trace);
        *result=vm->error; return 0;
    }
    vm->result=JS_ToCString(ctx,value);
    JS_FreeValue(ctx,value);
    *result=vm->result ? vm->result : "Empty result";
    return vm->result != NULL;
}
int drive_eval(DriveVM* vm, const char* source, const char** result) {
    return store_value(vm, JS_Eval(vm->ctx,source,strlen(source),"ApexGT.js",JS_EVAL_TYPE_GLOBAL),result);
}
int drive_tick(DriveVM* vm, const char* input, const char** result) {
    JSContext* ctx=vm->ctx;
    if (JS_IsUndefined(vm->advance)) {
        JSValue g=JS_GetGlobalObject(ctx);
        vm->advance=JS_GetPropertyStr(ctx,g,"apexFrame");
        JS_FreeValue(ctx,g);
    }
    JSValue arg=JS_NewString(ctx,input);
    JSValue out=JS_Call(ctx,vm->advance,JS_UNDEFINED,1,&arg);
    JS_FreeValue(ctx,arg);
    return store_value(vm,out,result);
}
void drive_destroy(DriveVM* vm) {
    if (!vm) return;
    if (vm->result) JS_FreeCString(vm->ctx,vm->result);
    JS_FreeValue(vm->ctx,vm->advance);
    JS_FreeContext(vm->ctx);
    JS_FreeRuntime(vm->rt);
    free(vm);
}

// Read only the prefix the VM just filled. The buffer itself always has
// the exact advertised capacity and remains owned by QuickJS.
static int read_samples(DriveVM *vm,const char* name,double* dst,int capacity,int count){
    if(!vm||!dst||count<=0||count>capacity)return 0;
    JSContext* ctx=vm->ctx;
    JSValue global=JS_GetGlobalObject(ctx);
    JSValue view=JS_GetPropertyStr(ctx,global,name);
    size_t length=0;
    const void* data=JS_IsObject(view)?JS_GetArrayBuffer(ctx,&length,view):NULL;
    const int ok=data&&length==sizeof(double)*(size_t)capacity;
    if(ok)memcpy(dst,data,sizeof(double)*(size_t)count);
    JS_FreeValue(ctx,view);JS_FreeValue(ctx,global);
    return ok;
}
int drive_read_rivals(DriveVM *vm,double* dst,int capacity){
    return capacity==11*82&&read_samples(vm,"apexRivals",dst,capacity,capacity);
}
int drive_read_guide(DriveVM *vm,double* dst,int capacity,int count){
    if(capacity!=52*13||(count!=1&&count%13!=0))return 0;
    return read_samples(vm,"apexGuide",dst,capacity,count);
}
// The water array stays in the VM. Only its byte representation enters UE.
int drive_read_water(DriveVM *vm, unsigned char* dst, int capacity){
    if(!vm||!dst||capacity<=0)return 0;
    JSContext* ctx=vm->ctx;
    JSValue g=JS_GetGlobalObject(ctx);
    JSValue field=JS_GetPropertyStr(ctx,g,"apexWater");
    size_t bytes=0;
    const float* samples=JS_IsObject(field)?(const float*)JS_GetArrayBuffer(ctx,&bytes,field):NULL;
    const size_t count=bytes/sizeof(float);
    int n=0;
    if(samples&&count<=(size_t)capacity){
        for(size_t i=0;i<count;++i){
            float wet=samples[i]*255.f+0.5f;
            dst[n++]=(unsigned char)(wet<0?0:wet>255?255:wet);
        }
    }
    JS_FreeValue(ctx,field);JS_FreeValue(ctx,g);
    return n;
}
