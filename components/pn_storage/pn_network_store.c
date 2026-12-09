/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：PNWC v2 保存网络列表和当前索引，兼容 v1 单条凭据。
 * English: PNWC v2 stores saved profiles and the selected index, and imports v1 credentials.
 * 冻结：未知版本拒绝；临时载荷用后清零；不在任何输出中回显口令。
 * Frozen: unknown versions are rejected; temporary payloads are wiped after use; passwords are never echoed in outputs.
 */
#define _POSIX_C_SOURCE 200809L
#include "pn_network_store.h"
#include <stdio.h>
#include <string.h>
static void wipe(void *p,size_t n){volatile uint8_t *b=p;while(n--)*b++=0;}
void pn_network_wipe(pn_network_credentials_t *c){if(c)wipe(c,sizeof *c);}
static bool utf8(const char *s,size_t n){
    for(size_t i=0;i<n;){unsigned char c=(unsigned char)s[i];size_t len=c<0x80?1:(c>>5)==6?2:(c>>4)==14?3:(c>>3)==30?4:0;
        if(!len || i+len>n || (len==1 && c<32) || c==127)return false;
        for(size_t k=1;k<len;k++)if(((unsigned char)s[i+k]>>6)!=2)return false;
        i+=len;}
    return true;
}
pn_status_t pn_network_validate(const pn_network_credentials_t *c,bool allow_empty){
    if(!c)return PN_INVALID;
    size_t ssid=strnlen(c->ssid,sizeof c->ssid),pass=strnlen(c->password,sizeof c->password);
    if(ssid>PN_NETWORK_SSID_MAX || pass>PN_NETWORK_PASSWORD_MAX)return PN_INVALID;
    if(!ssid)return allow_empty && !pass?PN_OK:PN_INVALID;
    if(!utf8(c->ssid,ssid))return PN_INVALID;
    if(pass && pass<8)return PN_INVALID;
    for(size_t i=0;i<pass;i++)if((unsigned char)c->password[i]<32 || (unsigned char)c->password[i]>126)return PN_INVALID;
    return PN_OK;
}
pn_status_t pn_network_files(pn_journal_files_t *files,pn_media_t *media,const pn_media_lease_t *lease,const char *root,pn_journal_io_t *io){
    if(!root || !*root)return PN_INVALID;
    char a[PN_JOURNAL_PATH_MAX],b[PN_JOURNAL_PATH_MAX];int n=snprintf(a,sizeof a,"%s/network.a",root);
    if(n<0 || (size_t)n>=sizeof a)return PN_LIMIT;
    n=snprintf(b,sizeof b,"%s/network.b",root);
    if(n<0 || (size_t)n>=sizeof b)return PN_LIMIT;
    return pn_journal_files_init(files,media,lease,a,b,io);
}
typedef struct {
    pn_network_credentials_t entries[PN_NETWORK_MAX];
    unsigned count,active;
} profiles_t;
static unsigned locate(const profiles_t *list,const char *ssid){
    for(unsigned i=0;i<list->count;i++)if(!strcmp(list->entries[i].ssid,ssid))return i;
    return list->count;
}
static pn_status_t decode(const pn_record_t *r,profiles_t *list){
    const uint8_t *p=r->payload;
    if(r->size<6 || memcmp(p,"PNWC",4))return PN_CORRUPT;
    size_t at=6;
    unsigned count=1,active=0;
    if(p[4]==2){
        if(r->size<8)return PN_CORRUPT;
        count=p[6];active=p[7];at=8;
    }else if(p[4]!=1)return PN_UNSUPPORTED;
    if(p[5] || count>PN_NETWORK_MAX || (active && active>=count))return PN_CORRUPT;
    for(unsigned i=0;i<count;i++){
        if(at+2>r->size)return PN_CORRUPT;
        size_t n=p[at++],k=p[at++];
        if(n>PN_NETWORK_SSID_MAX || k>PN_NETWORK_PASSWORD_MAX || at+n+k>r->size)return PN_CORRUPT;
        pn_network_credentials_t *c=&list->entries[i];
        memcpy(c->ssid,p+at,n);at+=n;memcpy(c->password,p+at,k);at+=k;
        if(strlen(c->ssid)!=n || strlen(c->password)!=k || pn_network_validate(c,p[4]==1)!=PN_OK || locate(list,c->ssid)!=list->count)return PN_CORRUPT;
        if(n)list->count++;
    }
    list->active=active;return at==r->size?PN_OK:PN_CORRUPT;
}
static pn_status_t read_profiles(const pn_journal_io_t *io,profiles_t *list){
    pn_record_t r;pn_status_t s=pn_journal_load(io,&r);
    if(s==PN_OK)s=decode(&r,list);
    wipe(&r,sizeof r);return s;
}
static pn_status_t write_profiles(const pn_journal_io_t *io,const profiles_t *list){
    uint8_t data[PN_JOURNAL_PAYLOAD_MAX]={'P','N','W','C',2,0,(uint8_t)list->count,(uint8_t)list->active};
    size_t at=8;
    for(unsigned i=0;i<list->count;i++){
        const pn_network_credentials_t *c=&list->entries[i];size_t n=strlen(c->ssid),k=strlen(c->password);
        data[at++]=(uint8_t)n;data[at++]=(uint8_t)k;
        memcpy(data+at,c->ssid,n);at+=n;memcpy(data+at,c->password,k);at+=k;
    }
    pn_status_t status=pn_journal_save(io,data,at);wipe(data,sizeof data);return status;
}
pn_status_t pn_network_names(const pn_journal_io_t *io,pn_network_names_t *out){
    if(!io || !out)return PN_INVALID;
    profiles_t list={0};pn_status_t status=read_profiles(io,&list);
    if(status==PN_OK){
        *out=(pn_network_names_t){.count=list.count,.active=list.active};
        for(unsigned i=0;i<list.count;i++)strcpy(out->names[i],list.entries[i].ssid);
    }
    wipe(&list,sizeof list);return status;
}
pn_status_t pn_network_load(const pn_journal_io_t *io,pn_network_credentials_t *out){
    if(!io || !out)return PN_INVALID;
    profiles_t list={0};pn_status_t status=read_profiles(io,&list);
    if(status==PN_OK)*out=list.count?list.entries[list.active]:(pn_network_credentials_t){0};
    wipe(&list,sizeof list);return status;
}
pn_status_t pn_network_select(const pn_journal_io_t *io,const char *ssid){
    if(!io || !ssid)return PN_INVALID;
    profiles_t list={0};pn_status_t status=read_profiles(io,&list);
    if(status==PN_OK){
        unsigned index=locate(&list,ssid);
        if(index==list.count)status=PN_EMPTY;
        else if(index!=list.active){list.active=index;status=write_profiles(io,&list);}
    }
    wipe(&list,sizeof list);return status;
}
static pn_status_t change(profiles_t *list,const char *old,const pn_network_credentials_t *c){
    unsigned index=old?locate(list,old):(*c->ssid?locate(list,c->ssid):list->active);
    if(old && index==list->count)return PN_EMPTY;
    if(!*c->ssid){
        if(!list->count)return PN_OK;
        memmove(list->entries+index,list->entries+index+1,(list->count-index-1)*sizeof *c);
        list->count--;
        if(list->active==index)list->active=0;
        else if(list->active>index)list->active--;
    }else{
        unsigned existing=locate(list,c->ssid);
        if(old && existing!=index && existing<list->count)return PN_BUSY;
        if(index==list->count){if(index==PN_NETWORK_MAX)return PN_LIMIT;list->count++;}
        list->entries[index]=*c;list->active=index;
    }
    return PN_OK;
}
pn_status_t pn_network_replace(const pn_journal_io_t *io,const char *old,const pn_network_credentials_t *c){
    if(!io || pn_network_validate(c,true)!=PN_OK)return PN_INVALID;
    profiles_t list={0};pn_status_t status=read_profiles(io,&list);
    if(status==PN_OK || status==PN_EMPTY)status=change(&list,old,c);
    if(status==PN_OK)status=write_profiles(io,&list);
    wipe(&list,sizeof list);return status;
}
pn_status_t pn_network_save(const pn_journal_io_t *io,const pn_network_credentials_t *c){
    return pn_network_replace(io,NULL,c);
}
