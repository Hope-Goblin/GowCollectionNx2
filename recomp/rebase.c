/* Move a relocatable Vita module to another base: every absolute relocation gets the same delta. */
#include "container.h"
#include "reloc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c,char**v){ FILE*f=fopen(v[1],"rb"); fseek(f,0,2); size_t n=ftell(f); rewind(f); uint8_t*b=malloc(n); fread(b,1,n,f); fclose(f);
 vc_module m; char err[256]; if(vc_parse(b,n,&m,err,sizeof err)){printf("parse %s\n",err);return 1;} vr_table t; if(vr_parse(b,n,&m,&t,err,sizeof err)){printf("reloc %s\n",err);return 1;}
 uint32_t base=strtoul(v[3],0,16), old=0xffffffff; for(int i=0;i<m.phdr_count;i++) if(m.phdr[i].type==VC_PT_LOAD&&m.phdr[i].vaddr<old) old=m.phdr[i].vaddr; uint32_t d=base-old;
 for(uint32_t i=0;i<t.n;i++){ vr_entry*e=&t.v[i]; e->patch+=d; if(e->sym_seg!=VR_SEG_ABSOLUTE&&(e->code==2||e->code==38||(e->code>=43&&e->code<=48))) e->value+=d; else if(e->sym_seg!=VR_SEG_ABSOLUTE) printf("code %d\n",e->code);} 
 uint32_t phoff; memcpy(&phoff,b+28,4); for(int i=0;i<m.phdr_count;i++){ if(m.phdr[i].type!=VC_PT_LOAD) continue; m.phdr[i].vaddr+=d; memcpy(b+phoff+32*i+8,&m.phdr[i].vaddr,4);} 
 uint32_t ch,un,ou; vr_apply(b,n,&m,&t,&ch,&un,&ou); printf("%s -> %08x: %u relocs, %u changed, %u unsupported, %u outside\n",v[1],base,t.n,ch,un,ou);
 /* the relocation stream describes the old image: keep it, values are segment relative */
 f=fopen(v[2],"wb"); fwrite(b,1,n,f); fclose(f); return 0; }
