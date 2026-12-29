#include "retrolaunch.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RL_SHA1_ROTL(x,n) (((x)<<(n))|((x)>>(32-(n))))

int rl_sha1(const unsigned char *data, size_t length, char out[41]) {
	uint32_t h0=0x67452301u,h1=0xefcdab89u,h2=0x98badcfeu,h3=0x10325476u,h4=0xc3d2e1f0u;
	unsigned char block[64];
	uint64_t bits=(uint64_t)length*8u;
	size_t offset=0u, used, i;
	if(!data||!out)return 0;
	while(length-offset>=64u){
		uint32_t w[80],a,b,c,d,e,f,k,temp;
		memcpy(block,data+offset,64u);
		for(i=0;i<16u;++i)w[i]=(uint32_t)block[i*4]<<24|(uint32_t)block[i*4+1]<<16|(uint32_t)block[i*4+2]<<8|(uint32_t)block[i*4+3];
		for(i=16u;i<80u;++i)w[i]=RL_SHA1_ROTL(w[i-3]^w[i-8]^w[i-14]^w[i-16],1);
		a=h0;b=h1;c=h2;d=h3;e=h4;
		for(i=0;i<80u;++i){
			if(i<20u){f=(b&c)|((~b)&d);k=0x5a827999u;}
			else if(i<40u){f=b^c^d;k=0x6ed9eba1u;}
			else if(i<60u){f=(b&c)|(b&d)|(c&d);k=0x8f1bbcdcu;}
			else{f=b^c^d;k=0xca62c1d6u;}
			temp=RL_SHA1_ROTL(a,5)+f+e+k+w[i];e=d;d=c;c=RL_SHA1_ROTL(b,30);b=a;a=temp;
		}
		h0+=a;h1+=b;h2+=c;h3+=d;h4+=e;offset+=64u;
	}
	used=length-offset; memcpy(block,data+offset,used);block[used++]=0x80u;
	if(used>56u){memset(block+used,0,64u-used);{uint32_t w[80],a,b,c,d,e,f,k,temp;size_t j;for(j=0;j<16u;++j)w[j]=(uint32_t)block[j*4]<<24|(uint32_t)block[j*4+1]<<16|(uint32_t)block[j*4+2]<<8|(uint32_t)block[j*4+3];for(j=16;j<80;++j)w[j]=RL_SHA1_ROTL(w[j-3]^w[j-8]^w[j-14]^w[j-16],1);a=h0;b=h1;c=h2;d=h3;e=h4;for(j=0;j<80;++j){if(j<20){f=(b&c)|((~b)&d);k=0x5a827999u;}else if(j<40){f=b^c^d;k=0x6ed9eba1u;}else if(j<60){f=(b&c)|(b&d)|(c&d);k=0x8f1bbcdcu;}else{f=b^c^d;k=0xca62c1d6u;}temp=RL_SHA1_ROTL(a,5)+f+e+k+w[j];e=d;d=c;c=RL_SHA1_ROTL(b,30);b=a;a=temp;}h0+=a;h1+=b;h2+=c;h3+=d;h4+=e;}used=0u;}
	memset(block+used,0,56u-used);
	for(i=0;i<8u;++i)block[56u+i]=(unsigned char)(bits>>(56u-8u*i));
	{uint32_t w[80],a,b,c,d,e,f,k,temp;size_t j;for(j=0;j<16u;++j)w[j]=(uint32_t)block[j*4]<<24|(uint32_t)block[j*4+1]<<16|(uint32_t)block[j*4+2]<<8|(uint32_t)block[j*4+3];for(j=16;j<80;++j)w[j]=RL_SHA1_ROTL(w[j-3]^w[j-8]^w[j-14]^w[j-16],1);a=h0;b=h1;c=h2;d=h3;e=h4;for(j=0;j<80;++j){if(j<20){f=(b&c)|((~b)&d);k=0x5a827999u;}else if(j<40){f=b^c^d;k=0x6ed9eba1u;}else if(j<60){f=(b&c)|(b&d)|(c&d);k=0x8f1bbcdcu;}else{f=b^c^d;k=0xca62c1d6u;}temp=RL_SHA1_ROTL(a,5)+f+e+k+w[j];e=d;d=c;c=RL_SHA1_ROTL(b,30);b=a;a=temp;}h0+=a;h1+=b;h2+=c;h3+=d;h4+=e;}
	snprintf(out,41,"%08x%08x%08x%08x%08x",h0,h1,h2,h3,h4);
	return 1;
}
