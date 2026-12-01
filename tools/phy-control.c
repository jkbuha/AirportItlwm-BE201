#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=2 || (strcmp(argv[1],"linkap")&&strcmp(argv[1],"linklegacy")&&strcmp(argv[1],"fwreorder")&&strcmp(argv[1],"swreorder")&&strcmp(argv[1],"scan124")&&strcmp(argv[1],"scan124long")&&strcmp(argv[1],"scanall")&&strcmp(argv[1],"scansurveyoff")&&strcmp(argv[1],"width40")&&strcmp(argv[1],"width20")&&strcmp(argv[1],"ht")&&strcmp(argv[1],"legacy")&&strcmp(argv[1],"confirm")&&strcmp(argv[1],"1")&&strcmp(argv[1],"32")&&strcmp(argv[1],"window1")&&strcmp(argv[1],"window4")&&strcmp(argv[1],"window32")&&strcmp(argv[1],"qoson")&&strcmp(argv[1],"qosoff")&&strcmp(argv[1],"rxbaon")&&strcmp(argv[1],"rxbaoff"))){fprintf(stderr,"Usage: phy-control linkap|linklegacy|fwreorder|swreorder|width20|width40|ht|legacy|confirm|1|32|window1|window4|window32|qoson|qosoff|rxbaon|rxbaoff\n");return 1;}
 io_iterator_t it=0;kern_return_t rc=IOServiceGetMatchingServices(kIOMainPortDefault,IOServiceMatching("AirportItlwm"),&it);if(rc)return 2;
 io_service_t service;int found=0;
 while((service=IOIteratorNext(it))){
  CFTypeRef version=IORegistryEntryCreateCFProperty(service,CFSTR("BE201IntegrationVersion"),kCFAllocatorDefault,0);
  if(version&&(CFEqual(version,CFSTR("native-airport-stage74"))||CFEqual(version,CFSTR("native-airport-stage75"))||CFEqual(version,CFSTR("native-airport-stage76"))||CFEqual(version,CFSTR("native-airport-stage77"))||CFEqual(version,CFSTR("native-airport-stage78"))||CFEqual(version,CFSTR("native-airport-stage79"))||CFEqual(version,CFSTR("native-airport-stage80"))||CFEqual(version,CFSTR("native-airport-stage81"))||CFEqual(version,CFSTR("native-airport-stage82"))||CFEqual(version,CFSTR("native-airport-stage83"))||CFEqual(version,CFSTR("native-airport-stage84"))||CFEqual(version,CFSTR("native-airport-stage85"))||CFEqual(version,CFSTR("native-airport-stage86"))||CFEqual(version,CFSTR("native-airport-stage87"))||CFEqual(version,CFSTR("native-airport-stage88"))||CFEqual(version,CFSTR("native-airport-stage89"))||CFEqual(version,CFSTR("native-airport-stage90"))||CFEqual(version,CFSTR("native-airport-stage92"))||CFEqual(version,CFSTR("native-airport-stage93"))||CFEqual(version,CFSTR("native-airport-stage94"))||CFEqual(version,CFSTR("native-airport-stage95"))||CFEqual(version,CFSTR("native-airport-stage96"))||CFEqual(version,CFSTR("native-airport-stage97"))||CFEqual(version,CFSTR("native-airport-stage98"))||CFEqual(version,CFSTR("native-airport-stage99")))){
   CFStringRef key=CFSTR("BE201HTEnabled");CFTypeRef value=!strcmp(argv[1],"ht")?kCFBooleanTrue:kCFBooleanFalse;CFNumberRef number=NULL;
   if(!strcmp(argv[1],"scan124")||!strcmp(argv[1],"scan124long")||!strcmp(argv[1],"scanall")||!strcmp(argv[1],"scansurveyoff")){
    int n=!strcmp(argv[1],"scan124")?124:!strcmp(argv[1],"scan124long")?380:!strcmp(argv[1],"scanall")?255:0;
    key=CFSTR("BE201ScanSurvey");number=CFNumberCreate(kCFAllocatorDefault,kCFNumberIntType,&n);value=number;
   }
   if(!strcmp(argv[1],"width40")||!strcmp(argv[1],"width20")){key=CFSTR("BE201Width40Enabled");value=!strcmp(argv[1],"width40")?kCFBooleanTrue:kCFBooleanFalse;}
   if(!strcmp(argv[1],"linkap")||!strcmp(argv[1],"linklegacy")){key=CFSTR("BE201LinkLegacyTrial");value=!strcmp(argv[1],"linklegacy")?kCFBooleanTrue:kCFBooleanFalse;}
   if(!strcmp(argv[1],"fwreorder")||!strcmp(argv[1],"swreorder")){key=CFSTR("BE201FirmwareReorder");value=!strcmp(argv[1],"fwreorder")?kCFBooleanTrue:kCFBooleanFalse;}
   if(!strcmp(argv[1],"confirm")){key=CFSTR("BE201HTConfirm");value=kCFBooleanTrue;}
   if(!strcmp(argv[1],"1")||!strcmp(argv[1],"32")){int limit=!strcmp(argv[1],"1")?1:32;key=CFSTR("BE201RXBatchLimit");number=CFNumberCreate(kCFAllocatorDefault,kCFNumberIntType,&limit);value=number;}
   if(!strcmp(argv[1],"window1")||!strcmp(argv[1],"window4")||!strcmp(argv[1],"window32")||!strcmp(argv[1],"qoson")||!strcmp(argv[1],"qosoff")){
    int n=!strcmp(argv[1],"window1")?1:!strcmp(argv[1],"window4")?4:!strcmp(argv[1],"window32")?32:!strcmp(argv[1],"qoson")?101:100;
    key=CFSTR("BE201TXTest");number=CFNumberCreate(kCFAllocatorDefault,kCFNumberIntType,&n);value=number;
   }
   if(!strcmp(argv[1],"rxbaon")||!strcmp(argv[1],"rxbaoff")){
    key=CFSTR("BE201RXBAEnabled");value=!strcmp(argv[1],"rxbaon")?kCFBooleanTrue:kCFBooleanFalse;
   }
   const void *keys[]={key},*values[]={value};CFDictionaryRef request=CFDictionaryCreate(kCFAllocatorDefault,keys,values,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
   rc=IORegistryEntrySetCFProperties(service,request);CFRelease(request);if(number)CFRelease(number);found=1;
   printf("PHY control %s: result=0x%x\n",argv[1],rc);
   CFRelease(version);IOObjectRelease(service);break;
  }
  if(version)CFRelease(version);IOObjectRelease(service);
 }
 IOObjectRelease(it);if(!found){fprintf(stderr,"A supported stage74–93 driver is not loaded.\n");return 3;}return rc?4:0;
}
