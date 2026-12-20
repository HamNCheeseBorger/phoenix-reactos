/* SPDX-License-Identifier: GPL-2.0-or-later
 * Host fixture for the exact HAL parser, not physical hardware validation. */
#include <stdio.h>
#include <string.h>
#include "phoenix_platform_profile.h"
static unsigned pass,fail;
#define CHECK(label,expr) do { int check_ok=!!(expr);printf("%s %s\n",check_ok?"PASS":"FAIL",label);if(check_ok)++pass;else ++fail; } while(0)
static void fix(unsigned char *t,unsigned int n)
{
    unsigned char sum=0;unsigned int i;
    t[9]=0;for(i=0;i<n;++i)sum=(unsigned char)(sum+t[i]);
    t[9]=(unsigned char)(0-sum);
}
int main(void)
{
    unsigned char t[276]={0};unsigned int p=99,i;
    memcpy(t,"FACP",4);t[4]=20;t[5]=1;t[8]=6;
    for(i=0;i<=8;++i){t[45]=(unsigned char)i;fix(t,sizeof(t));p=99;CHECK("valid checksummed ACPI profile decoded",PhxReadAcpiProfile(t,sizeof(t),&p)&&p==i);}
    t[45]=255;fix(t,sizeof(t));CHECK("reserved profile maps to unspecified",PhxReadAcpiProfile(t,sizeof(t),&p)&&p==0);
    t[45]=2;fix(t,sizeof(t));t[8]=1;fix(t,sizeof(t));p=99;CHECK("ACPI 1.0 reserved profile rejected",!PhxReadAcpiProfile(t,sizeof(t),&p)&&p==99);
    t[8]=6;fix(t,sizeof(t));t[45]=3;CHECK("corrupt checksum rejected",!PhxReadAcpiProfile(t,sizeof(t),&p)&&p==99);
    fix(t,sizeof(t));CHECK("truncated mapped span rejected",!PhxReadAcpiProfile(t,sizeof(t)-1,&p)&&p==99);
    CHECK("short header rejected",!PhxReadAcpiProfile(t,45,&p));
    t[0]='X';fix(t,sizeof(t));CHECK("wrong table signature rejected",!PhxReadAcpiProfile(t,sizeof(t),&p));
    t[0]='F';t[4]=45;t[5]=0;fix(t,45);CHECK("declared table shorter than field rejected",!PhxReadAcpiProfile(t,sizeof(t),&p));
    t[4]=0;t[5]=32;CHECK("oversized declaration rejected",!PhxReadAcpiProfile(t,sizeof(t),&p));
    CHECK("null table rejected",!PhxReadAcpiProfile(NULL,276,&p));
    CHECK("null profile rejected",!PhxReadAcpiProfile(t,sizeof(t),NULL));
    for(i=1;i<8;++i)
        CHECK("specified profile takes precedence over battery state",
              PhxResolvePlatformRole(i,1,1,1)==i && PhxResolvePlatformRole(i,2,1,0)==i);
    CHECK("V1 slate maps to mobile",PhxResolvePlatformRole(8,1,0,0)==2);
    CHECK("V2 slate represented",PhxResolvePlatformRole(8,2,0,0)==8);
    CHECK("reserved version unspecified",
          PhxResolvePlatformRole(2,0,1,1)==0 && PhxResolvePlatformRole(0,3,1,1)==0);
    CHECK("reserved role unspecified",PhxResolvePlatformRole(9,2,1,1)==0);
    for(i=1;i<=2;++i)
    {
        CHECK("missing profile with battery selects mobile",PhxResolvePlatformRole(0,i,1,1)==2);
        CHECK("missing profile without battery selects desktop",PhxResolvePlatformRole(0,i,1,0)==1);
        CHECK("battery query failed, role remains unspecified",PhxResolvePlatformRole(0,i,0,1)==0 &&
              PhxResolvePlatformRole(0,i,0,0)==0);
    }
    printf("PARSER pass=%u fail=%u\nCOMPLETE\n",pass,fail);return fail?1:0;
}
