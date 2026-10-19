#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <unistd.h>
int main(void){
 if(geteuid()!=0){fprintf(stderr,"Run with sudo to start the deferred BE201 firmware.\n");return 1;}
 io_iterator_t it=0;kern_return_t rc=IOServiceGetMatchingServices(kIOMainPortDefault,IOServiceMatching("AirportItlwm"),&it);if(rc)return 2;
 io_service_t service;int found=0;
 while((service=IOIteratorNext(it))){
  CFTypeRef deferred=IORegistryEntryCreateCFProperty(service,CFSTR("BE201DeferFirmware"),kCFAllocatorDefault,0);
  if(deferred && CFEqual(deferred,kCFBooleanTrue)){
   const void *keys[]={CFSTR("BE201StartFirmware")};const void *values[]={kCFBooleanTrue};
   CFDictionaryRef request=CFDictionaryCreate(kCFAllocatorDefault,keys,values,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
   fprintf(stderr,"Starting integrated BE201 firmware after desktop boot...\n");rc=IORegistryEntrySetCFProperties(service,request);CFRelease(request);found=1;
   printf("Firmware start returned 0x%x\n",rc);CFRelease(deferred);IOObjectRelease(service);break;
  }
  if(deferred)CFRelease(deferred);IOObjectRelease(service);
 }
 IOObjectRelease(it);if(!found){fprintf(stderr,"No deferred integrated BE201 driver found.\n");return 3;}return rc?4:0;
}
