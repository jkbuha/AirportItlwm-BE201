#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=2 || (strcmp(argv[1],"1") && strcmp(argv[1],"32"))){fprintf(stderr,"Usage: rx-batch-control 1|32\n");return 1;}
 io_iterator_t it=0;kern_return_t rc=IOServiceGetMatchingServices(kIOMainPortDefault,IOServiceMatching("AirportItlwm"),&it);if(rc)return 2;
 io_service_t service;int found=0;
 while((service=IOIteratorNext(it))){
  CFTypeRef version=IORegistryEntryCreateCFProperty(service,CFSTR("BE201IntegrationVersion"),kCFAllocatorDefault,0);
  if(version && CFEqual(version,CFSTR("native-airport-stage63"))){
   int limit=strcmp(argv[1],"1")?32:1;CFNumberRef number=CFNumberCreate(kCFAllocatorDefault,kCFNumberIntType,&limit);
   const void *keys[]={CFSTR("BE201RXBatchLimit")};const void *values[]={number};
   CFDictionaryRef request=CFDictionaryCreate(kCFAllocatorDefault,keys,values,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
   rc=IORegistryEntrySetCFProperties(service,request);CFRelease(request);CFRelease(number);found=1;
   printf("RX batch limit %s: result=0x%x (live; no radio reset)\n",argv[1],rc);
   CFRelease(version);IOObjectRelease(service);break;
  }
  if(version)CFRelease(version);IOObjectRelease(service);
 }
 IOObjectRelease(it);if(!found){fprintf(stderr,"Stage63 is not loaded.\n");return 3;}return rc?4:0;
}
