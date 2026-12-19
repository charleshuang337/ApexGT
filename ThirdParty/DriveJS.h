#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef struct DriveVM DriveVM;
DriveVM* drive_create(void);
int drive_eval(DriveVM*, const char* source, const char** result);
int drive_tick(DriveVM*, const char* input, const char** result);
int drive_load_plans(DriveVM*, const unsigned char*, int);
int drive_read_water(DriveVM*, unsigned char* dst, int capacity);
int drive_read_rivals(DriveVM*, double* dst, int capacity);
int drive_read_guide(DriveVM*, double* dst, int capacity, int count);
void drive_destroy(DriveVM*);
#ifdef __cplusplus
}
#endif
