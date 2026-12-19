// Offline runner built against the identical VM linked into UE. No browser globals.
#include "DriveJS.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <windows.h>
static char *readfile(const char *path){
    FILE* f=fopen(path,"rb");
    if(!f)return NULL;
    fseek(f,0,SEEK_END);
    long n=ftell(f);rewind(f);
    char* src=malloc(n+1);fread(src,1,n,f);fclose(f);src[n]=0;
    return src;
}
int main(int argc, char** argv){
    SetConsoleOutputCP(CP_UTF8);
    DriveVM* vm=drive_create();
    if(argc>1){
        char filepath[2048];
        snprintf(filepath,sizeof(filepath),"%s",argv[1]);
        char* base=strrchr(filepath,'/');
        if(!base)base=strrchr(filepath,'\\');
        strcpy_s(base?base+1:filepath,sizeof(filepath)-(base?(size_t)(base+1-filepath):0),"plans.bin");
        FILE* f=fopen(filepath,"rb");
        if(f){
            fseek(f,0,SEEK_END); int length=(int)ftell(f);rewind(f);
            unsigned char* data=malloc(length);
            if(!data||(int)fread(data,1,length,f)!=length||!drive_load_plans(vm,data,length))return 3;
            fclose(f);free(data);
        }
    }
    const char *out=0;
    for(int i=1;i<argc;i++){
        clock_t before=clock();
        char* src=readfile(argv[i]);
        if(!src){fprintf(stderr,"file not found: %s\n",argv[i]);return 2;}
        int ok=drive_eval(vm,src,&out);
        printf("%s %.1f ms\n%s\n",argv[i],1000.*(clock()-before)/CLOCKS_PER_SEC,out);fflush(stdout);
        free(src);if(!ok)return 1;
    }
    // Read the VM-owned line once, then verify that truncated and oversize
    // requests leave the untouched tail intact. Only the transport test
    // explicitly supplies a fixture marker.
    for(int i=2;i<argc;i++)if(strstr(argv[i],"guide-buffer.js")){
        double samples[52*13+1];
        samples[52*13]=872165.;
        if(!drive_read_guide(vm,samples,52*13,52*13)||
            drive_read_guide(vm,samples,52*13,52*13+13)||
            drive_read_guide(vm,samples,52*13,12)||
            drive_read_guide(vm,samples,52*13-1,13)||
            drive_read_guide(vm,samples,52*13,-1)||samples[52*13]!=872165.)return 4;
    }
    drive_destroy(vm);
    return 0;
}
