/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：从完整验证的ZIP资源建立EPUB出版物元数据与章节身份。
 * English: build EPUB publication metadata and chapter identities from fully verified ZIP resources.
 * 冻结：不读整本正文，不发布部分OPF；源和ZIP由调用方保活。
 * Frozen: no whole-book prose reads or partial OPF publication; callers keep source and ZIP alive.
 */
#include "pn_profile.h"
#include "pn_cancel.h"
#include "pn_epub.h"
#include "pn_epub_diag.h"
#include "pn_xhtml.h"
#include "pn_resource.h"
#include <string.h>
#define OCF "urn:oasis:names:tc:opendocument:xmlns:container|"
#define OPF "http://www.idpf.org/2007/opf|"
#define DC "http://purl.org/dc/elements/1.1/|"
typedef struct {char *id,*path;uint32_t index;uint64_t unpacked;pn_epub_media_t media;bool nav,cover,missing;} item_t;
typedef struct {char *idref;item_t *item;bool linear;} spine_t;
#define PN_EPUB_MISSING_MAX 4
typedef struct {
    pn_pool_t *pool;pn_zip_t *zip;pn_epub_info_t info;
    item_t **items;size_t item_capacity;spine_t *spine;size_t spine_capacity;size_t *spine_by_path;bool has_svg_spine;
    size_t missing_count;char missing_first[PN_ZIP_PATH_MAX]; ///< manifest已声明但ZIP缺失的资源数与首个路径 / Manifest resources absent from the ZIP, and the first path
    char absent_paths[PN_EPUB_MISSING_MAX][PN_ZIP_PATH_MAX];uint8_t absent_next; ///< 近期确认缺失的资源，避免逐章重复扫描 / Recent confirmed misses so chapters do not rescan
    uint8_t *chapter; ///< 单个已验证章节缓存 / One verified chapter cache
    size_t chapter_size,chapter_borrows; ///< 长度与活动借用数 / Size and active borrow count
    char chapter_path[PN_ZIP_PATH_MAX]; ///< 本会话的资源路径 / Resource path within this session
} epub_t;
enum {UNKNOWN,CONTAINER,ROOTFILES,ROOTFILE,PACKAGE,METADATA,LEGACY_DC,LEGACY_EXT,MANIFEST,SPINE,TITLE,CREATOR,IDENTIFIER,LANGUAGE,META_LAYOUT,OTHER_META};
typedef struct {
    epub_t *book;unsigned depth,tags[PN_XML_DEPTH_MAX+1];bool container;
    unsigned sections;char uid[PN_EPUB_ID_MAX],toc[PN_EPUB_ID_MAX],cover[PN_EPUB_ID_MAX];
    char *capture;size_t capture_size,capture_length;unsigned capture_depth;
    char layout[32];bool root;
} parse_t;
static const char *attr(const char *const *attrs,const char *name){
    for(size_t i=0;attrs[i];i+=2)if(!strcmp(attrs[i],name))return attrs[i+1];
    return NULL;
}
static pn_status_t copy(char *out,size_t cap,const char *value){
    if(!value || !*value)return PN_CORRUPT;
    size_t n=strlen(value);if(n>=cap)return PN_LIMIT;
    memcpy(out,value,n+1);return PN_OK;
}
static bool token(const char *value,const char *wanted){
    if(!value)return false;
    size_t n=strlen(wanted);
    while(*value){value+=strspn(value," \t\r\n");size_t size=strcspn(value," \t\r\n");
        if(size==n && !memcmp(value,wanted,n))return true;
        value+=size;
    }
    return false;
}
static bool id_valid(const char *id){
    return id && *id && strlen(id)<PN_EPUB_ID_MAX && !strpbrk(id," \t\r\n");
}
static void *grow(epub_t *b,void *old,size_t count,size_t width,size_t *capacity){
    if(count>=PN_EPUB_ITEMS_MAX)return NULL;
    size_t next=*capacity?*capacity*2:16;if(next>PN_EPUB_ITEMS_MAX)next=PN_EPUB_ITEMS_MAX;
    void *array=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,next*width);if(!array)return NULL;
    if(count)memcpy(array,old,count*width);
    pn_free(old);*capacity=next;return array;
}
static bool absent_known(const epub_t *b,const char *path){
    for(size_t i=0;i<PN_EPUB_MISSING_MAX;i++)if(*b->absent_paths[i] && !strcmp(b->absent_paths[i],path))return true;
    return false;
}
static bool absent_add(epub_t *b,const char *path){
    if(absent_known(b,path))return false;
    strcpy(b->absent_paths[b->absent_next],path);b->absent_next=(uint8_t)((b->absent_next+1)%PN_EPUB_MISSING_MAX);return true;
}
static pn_epub_media_t media_type(const char *value){
    if(!strcmp(value,"application/xhtml+xml"))return PN_EPUB_XHTML;
    if(!strcmp(value,"application/x-dtbncx+xml"))return PN_EPUB_NCX;
    if(!strcmp(value,"image/svg+xml"))return PN_EPUB_SVG;
    if(!strncmp(value,"image/",6))return PN_EPUB_IMAGE;
    if(!strcmp(value,"text/css"))return PN_EPUB_CSS;
    if(!strncmp(value,"font/",5) || !strcmp(value,"application/vnd.ms-opentype"))return PN_EPUB_FONT;
    return PN_EPUB_OTHER;
}
static void note_missing(epub_t *b,const char *id,const char *path){
    size_t ordinal=b->missing_count++;
    if(!ordinal)strcpy(b->missing_first,path);
    // 逐条警告最多8条，坏包不能刷爆串口；总数与首个路径由resolve阶段汇总。/ At most eight per-entry warnings; the resolve stage summarizes the total and first path.
    if(ordinal<8)EPUBW("manifest missing id=%s path=%s",id,path);
}
static pn_status_t add_item(parse_t *p,const char *const *attrs){
    epub_t *b=p->book;const char *id=attr(attrs,"id"),*href=attr(attrs,"href"),*type=attr(attrs,"media-type");
    if(!id_valid(id) || !href || !*href || !type || !*type){EPUBDBG("step=manifest result=10 id=%s href=%s type=%s",id?id:"-",href?href:"-",type?type:"-");return PN_CORRUPT;}
    if(b->info.manifest_count>=PN_EPUB_ITEMS_MAX){EPUBDBG("step=manifest result=5 href=%s",href);return PN_LIMIT;}
    char path[PN_ZIP_PATH_MAX],fragment[PN_RESOURCE_FRAGMENT_MAX];
    pn_status_t status=pn_resource_resolve(b->info.package_path,href,path,fragment);
    if(status!=PN_OK){EPUBDBG("step=manifest result=%d href=%s",(int)status,href);return status;}
    if(*fragment){EPUBDBG("step=manifest result=9 reason=fragment href=%s",href);return PN_UNSUPPORTED;}
    uint32_t index=0;pn_zip_info_t info={0};bool missing=false;
    status=pn_zip_find(b->zip,path,&index);
    if(status==PN_EMPTY){
        // 精确名未命中时按ASCII大小写不敏感回退；ZIP层记录命中日志，这里只取真实条目名。
        // On an exact miss fall back to ASCII case-insensitive matching; the ZIP layer logs the hit and this only adopts the real name.
        status=pn_zip_find_ci(b->zip,path,&index);
    }
    if(status==PN_OK){
        status=pn_zip_info(b->zip,index,&info);
        if(status==PN_OK && info.directory){EPUBDBG("step=manifest result=10 reason=directory id=%s path=%s",id,path);return PN_CORRUPT;}
    }else if(status==PN_EMPTY){
        // 精确名与大小写回退都未命中：先记录缺失，spine解析后再裁决是否必需。
        // Both the exact name and the case-insensitive fallback missed: record the loss, then decide after spine resolution whether it is mandatory.
        missing=true;status=PN_OK;
    }
    if(status!=PN_OK){EPUBDBG("step=manifest result=%d id=%s path=%s",(int)status,id,path);return status;}
    if(missing)note_missing(b,id,path);
    else strcpy(path,info.path);
    if(b->info.manifest_count==b->item_capacity){
        void *next=grow(b,b->items,b->info.manifest_count,sizeof *b->items,&b->item_capacity);if(!next){EPUBDBG("step=manifest result=5 id=%s",id);return PN_NO_MEMORY;}b->items=next;
    }
    size_t id_size=strlen(id)+1,path_size=strlen(path)+1;
    item_t *item=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,sizeof *item+id_size+path_size);if(!item){EPUBDBG("step=manifest result=5 id=%s",id);return PN_NO_MEMORY;}
    *item=(item_t){.id=(char *)(item+1),.path=(char *)(item+1)+id_size,.index=missing?UINT32_MAX:index,.unpacked=info.unpacked,.media=media_type(type),
        .nav=token(attr(attrs,"properties"),"nav"),.cover=token(attr(attrs,"properties"),"cover-image"),.missing=missing};
    memcpy(item->id,id,id_size);memcpy(item->path,path,path_size);b->items[b->info.manifest_count++]=item;return PN_OK;
}
static pn_status_t add_spine(parse_t *p,const char *const *attrs){
    epub_t *b=p->book;const char *id=attr(attrs,"idref"),*linear=attr(attrs,"linear");
    if(!id_valid(id) || (linear && strcmp(linear,"yes") && strcmp(linear,"no"))){EPUBDBG("step=spine_item result=10 idref=%s linear=%s",id?id:"-",linear?linear:"-");return PN_CORRUPT;}
    if(b->info.spine_count>=PN_EPUB_ITEMS_MAX){EPUBDBG("step=spine_item result=5 idref=%s",id);return PN_LIMIT;}
    if(b->info.spine_count==b->spine_capacity){
        void *next=grow(b,b->spine,b->info.spine_count,sizeof *b->spine,&b->spine_capacity);if(!next){EPUBDBG("step=spine_item result=5 idref=%s",id);return PN_NO_MEMORY;}b->spine=next;
    }
    char *saved=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,strlen(id)+1);if(!saved){EPUBDBG("step=spine_item result=5 idref=%s",id);return PN_NO_MEMORY;}strcpy(saved,id);
    b->spine[b->info.spine_count++]=(spine_t){.idref=saved,.linear=!linear || strcmp(linear,"no")};return PN_OK;
}
static void capture(parse_t *p,char *out,size_t size){
    if(*out)return;
    p->capture=out;p->capture_size=size;p->capture_length=0;p->capture_depth=p->depth;
}
static pn_status_t start(void *ctx,const char *name,const char *const *attrs){
    parse_t *p=ctx;epub_t *b=p->book;if(++p->depth>PN_XML_DEPTH_MAX)return PN_LIMIT;
    unsigned parent=p->tags[p->depth-1];p->tags[p->depth]=UNKNOWN;
    if(attr(attrs,"http://www.w3.org/XML/1998/namespace|base"))return PN_UNSUPPORTED;
    if(p->depth==1){
        if(p->container){if(strcmp(name,OCF "container"))return PN_CORRUPT;p->tags[1]=CONTAINER;}
        else{
            if(strcmp(name,OPF "package"))return PN_CORRUPT;
            const char *version=attr(attrs,"version");if(!version)return PN_CORRUPT;
            if(!strcmp(version,"2.0"))b->info.version=2;else if(!strcmp(version,"3.0") || !strcmp(version,"3.1"))b->info.version=3;else return PN_UNSUPPORTED;
            pn_status_t status=copy(p->uid,sizeof p->uid,attr(attrs,"unique-identifier"));if(status!=PN_OK)return status;
            p->tags[1]=PACKAGE;
        }
        p->root=true;return PN_OK;
    }
    if(p->container){
        if(parent==CONTAINER && !strcmp(name,OCF "rootfiles"))p->tags[p->depth]=ROOTFILES;
        if(parent==ROOTFILES && !strcmp(name,OCF "rootfile")){
            const char *type=attr(attrs,"media-type"),*path=attr(attrs,"full-path");
            if(type && !strcmp(type,"application/oebps-package+xml") && !*b->info.package_path){
                if(!path || !*path)return PN_CORRUPT;
                char fragment[PN_RESOURCE_FRAGMENT_MAX];pn_status_t status=pn_resource_resolve("mimetype",path,b->info.package_path,fragment);
                if(status!=PN_OK)return status;
                if(*fragment)return PN_CORRUPT;
            }
        }
        return PN_OK;
    }
    unsigned section=0;
    if(parent==PACKAGE){
        if(!strcmp(name,OPF "metadata")){p->tags[p->depth]=METADATA;section=1;}
        if(!strcmp(name,OPF "manifest")){p->tags[p->depth]=MANIFEST;section=2;}
        if(!strcmp(name,OPF "spine")){p->tags[p->depth]=SPINE;section=4;
            const char *toc=attr(attrs,"toc");if(toc){pn_status_t status=copy(p->toc,sizeof p->toc,toc);if(status!=PN_OK)return status;}}
        if(section && (p->sections&section))return PN_CORRUPT;
        p->sections|=section;
    }
    if(parent==MANIFEST && !strcmp(name,OPF "item"))return add_item(p,attrs);
    if(parent==SPINE && !strcmp(name,OPF "itemref")){
        if(token(attr(attrs,"properties"),"rendition:layout-pre-paginated"))b->info.fixed_layout=true;
        return add_spine(p,attrs);
    }
    if(parent==METADATA && b->info.version==2){
        if(!strcmp(name,OPF "dc-metadata"))p->tags[p->depth]=LEGACY_DC;
        if(!strcmp(name,OPF "x-metadata"))p->tags[p->depth]=LEGACY_EXT;
    }
    if(parent==METADATA || parent==LEGACY_DC || parent==LEGACY_EXT){
        if(!strcmp(name,DC "title"))capture(p,b->info.title,sizeof b->info.title);
        else if(!strcmp(name,DC "creator"))capture(p,b->info.creator,sizeof b->info.creator);
        else if(!strcmp(name,DC "language"))capture(p,b->info.language,sizeof b->info.language);
        else if(!strcmp(name,DC "identifier")){
            const char *id=attr(attrs,"id");if(id && !strcmp(id,p->uid))capture(p,b->info.identifier,sizeof b->info.identifier);
        }else if(!strcmp(name,OPF "meta")){
            const char *key=attr(attrs,"name"),*property=attr(attrs,"property");
            if(key && !strcmp(key,"cover")){pn_status_t status=copy(p->cover,sizeof p->cover,attr(attrs,"content"));if(status!=PN_OK)return status;}
            if(property && !strcmp(property,"rendition:layout"))capture(p,p->layout,sizeof p->layout);
        }
    }
    return PN_OK;
}
static pn_status_t text(void *ctx,const char *value,size_t n){
    parse_t *p=ctx;if(!p->capture)return PN_OK;
    if(n>=p->capture_size-p->capture_length)return PN_LIMIT;
    memcpy(p->capture+p->capture_length,value,n);p->capture_length+=n;p->capture[p->capture_length]=0;return PN_OK;
}
static void trim(char *s){
    size_t start=strspn(s," \t\r\n"),size=strlen(s);
    while(size>start && strchr(" \t\r\n",s[size-1]))size--;
    memmove(s,s+start,size-start);s[size-start]=0;
}
static pn_status_t end(void *ctx,const char *name){
    (void)name;parse_t *p=ctx;
    if(p->capture && p->capture_depth==p->depth){trim(p->capture);p->capture=NULL;}
    if(p->depth)p->depth--;
    return PN_OK;
}
static pn_status_t stream_read(void *ctx,uint8_t *out,size_t cap,size_t *n){
    pn_zip_stream_t *stream=ctx;pn_status_t status=pn_zip_stream_read(stream,out,cap,n);
    return status==PN_EMPTY && !pn_zip_stream_verified(stream)?PN_CORRUPT:status;
}
static pn_status_t parse_xml(parse_t *p,const char *path,const uint8_t salt[16]){
    uint32_t index;pn_status_t status=pn_zip_find(p->book->zip,path,&index);
    if(status!=PN_OK){EPUBDBG("step=xml file=%s result=%d",path,(int)status);return status==PN_EMPTY?PN_CORRUPT:status;}
    pn_zip_stream_t stream={0};status=pn_zip_stream_open(p->book->zip,index,&stream);
    if(status==PN_OK){pn_xml_input_t input={&stream,stream_read};pn_xml_hooks_t hooks={start,end,text};
        status=pn_xml_parse(p->book->pool,&input,&hooks,p,32u*1024u*1024u,salt);}
    pn_zip_stream_close(&stream);
    if(status!=PN_OK)EPUBDBG("step=xml file=%s result=%d",path,(int)status);
    else EPUBDBG("step=xml file=%s result=0",path);
    return status;
}
static void sift(item_t **items,size_t root,size_t count){
    while(root<count/2){
        size_t child=root*2+1;
        if(child+1<count && strcmp(items[child]->id,items[child+1]->id)<0)child++;
        if(strcmp(items[root]->id,items[child]->id)>=0)break;
        item_t *swap=items[root];items[root]=items[child];items[child]=swap;root=child;
    }
}
static void sort_ids(item_t **items,size_t count){
    // 就地堆排序不依赖libc排序可能使用的额外分配。/ In-place heapsort avoids extra allocations that libc sorting may use.
    for(size_t root=count/2;root;root--)sift(items,root-1,count);
    for(size_t end=count;end>1;end--){item_t *swap=items[0];items[0]=items[end-1];items[end-1]=swap;sift(items,0,end-1);}
}
static int spine_order(epub_t *b,size_t a,size_t c){
    int order=strcmp(b->spine[a].item->path,b->spine[c].item->path);
    if(order)return order;
    return (a>c)-(a<c);
}
static void sift_spine(epub_t *b,size_t root,size_t count){
    size_t *indices=b->spine_by_path;
    while(root<count/2){size_t child=root*2+1;
        if(child+1<count && spine_order(b,indices[child],indices[child+1])<0)child++;
        if(spine_order(b,indices[root],indices[child])>=0)break;
        size_t swap=indices[root];indices[root]=indices[child];indices[child]=swap;root=child;
    }
}
static pn_status_t index_spine(epub_t *b){
    size_t count=b->info.spine_count;b->spine_by_path=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,count*sizeof *b->spine_by_path);
    if(!b->spine_by_path)return PN_NO_MEMORY;
    for(size_t i=0;i<count;i++){
        b->spine_by_path[i]=i;
        if(b->spine[i].item->media==PN_EPUB_SVG)b->has_svg_spine=true;
    }
    for(size_t root=count/2;root;root--)sift_spine(b,root-1,count);
    for(size_t end=count;end>1;end--){size_t swap=b->spine_by_path[0];b->spine_by_path[0]=b->spine_by_path[end-1];b->spine_by_path[end-1]=swap;sift_spine(b,0,end-1);}
    return PN_OK;
}
static item_t *find(epub_t *b,const char *id){
    size_t lo=0,hi=b->info.manifest_count;
    while(lo<hi){size_t mid=lo+(hi-lo)/2;if(strcmp(b->items[mid]->id,id)<0)lo=mid+1;else hi=mid;}
    // 重复id可能来自“缺失项+真实项”；优先返回真实项，缺失项只用于spine缺失诊断。
    // A duplicate id may come from a missing plus a real entry; prefer the real entry and keep the missing one only for spine-loss diagnostics.
    item_t *missing=NULL;
    for(;lo<b->info.manifest_count && !strcmp(b->items[lo]->id,id);lo++){
        if(!b->items[lo]->missing)return b->items[lo];
        missing=b->items[lo];
    }
    return missing;
}
static pn_status_t resolve_model(parse_t *p){
    epub_t *b=p->book;
    // 部分打包器保留package unique-identifier却漏掉dc:identifier；用声明值补齐身份并警告，不跳过其余校验。
    // Some packagers keep the package unique-identifier while omitting dc:identifier; adopt that declared value with a warning, skipping no other check.
    if(!*b->info.identifier && *p->uid){strcpy(b->info.identifier,p->uid);EPUBW("identifier missing; using unique-identifier=%s",p->uid);}
    if(!p->root || p->sections!=7 || !b->info.manifest_count || !b->info.spine_count || !*b->info.title || !*b->info.identifier){
        EPUBDBG("step=resolve result=10 root=%u sections=%u manifest=%u spine=%u title=%u id=%u",(unsigned)p->root,(unsigned)p->sections,(unsigned)b->info.manifest_count,(unsigned)b->info.spine_count,(unsigned)(b->info.title[0]!=0),(unsigned)(b->info.identifier[0]!=0));
        return PN_CORRUPT;
    }
    sort_ids(b->items,b->info.manifest_count);
    // 缺失资源会被剔除；重复id只在两个真实存在的资源之间才判损坏。/ Missing resources are dropped, so a duplicate id is corrupt only between two present resources.
    const char *previous=NULL;
    for(size_t i=0;i<b->info.manifest_count;i++){
        item_t *item=b->items[i];if(item->missing)continue;
        if(previous && !strcmp(previous,item->id)){EPUBDBG("step=resolve result=10 reason=duplicate_manifest id=%s",item->id);return PN_CORRUPT;}
        previous=item->id;
    }
    size_t linear=0;
    for(size_t i=0;i<b->info.spine_count;i++){
        spine_t *spine=&b->spine[i];spine->item=find(b,spine->idref);
        if(!spine->item){EPUBDBG("step=resolve result=10 reason=spine_idref n=%u idref=%s",(unsigned)i,spine->idref);return PN_CORRUPT;}
        // 章节是必需资源：manifest声明了但ZIP缺失仍按损坏失败，错误信息给出idref与声明路径。
        // Chapters are mandatory: a manifest entry absent from the ZIP still fails, reporting both idref and declared path.
        if(spine->item->missing){EPUBDBG("step=resolve result=10 reason=spine_missing n=%u idref=%s href=%s",(unsigned)i,spine->idref,spine->item->path);return PN_CORRUPT;}
        if(!pn_epub_content_media(spine->item->media)){EPUBDBG("step=resolve result=9 reason=spine_media n=%u id=%s path=%s media=%u",(unsigned)i,spine->item->id,spine->item->path,(unsigned)spine->item->media);return PN_UNSUPPORTED;}
        linear+=spine->linear;pn_free(spine->idref);spine->idref=NULL;
    }
    if(!linear){EPUBDBG("step=resolve result=10 reason=no_linear_spine spine=%u",(unsigned)b->info.spine_count);return PN_CORRUPT;}
    if(*p->toc){
        item_t *toc=find(b,p->toc);
        if(toc && toc->missing){EPUBW("manifest toc missing id=%s path=%s (ignored)",p->toc,toc->path);*p->toc=0;}
        else if(!toc || toc->media!=PN_EPUB_NCX){EPUBDBG("step=resolve result=10 reason=toc id=%s",p->toc);return PN_CORRUPT;}
        else strcpy(b->info.ncx_path,toc->path);
    }
    if(*p->cover){
        item_t *cover=find(b,p->cover);
        if(cover && cover->missing){EPUBW("manifest cover missing id=%s path=%s (ignored)",p->cover,cover->path);*p->cover=0;}
        else if(!cover || (cover->media!=PN_EPUB_IMAGE && cover->media!=PN_EPUB_SVG)){EPUBDBG("step=resolve result=10 reason=cover id=%s",p->cover);return PN_CORRUPT;}
        else{strcpy(b->info.cover_path,cover->path);b->info.cover_declared=true;}
    }
    for(size_t i=0;i<b->info.manifest_count;i++){
        item_t *item=b->items[i];if(item->missing)continue;
        if(!*p->toc && item->media==PN_EPUB_NCX && !*b->info.ncx_path)strcpy(b->info.ncx_path,item->path);
        if(item->nav){if(item->media!=PN_EPUB_XHTML || *b->info.nav_path){EPUBDBG("step=resolve result=10 reason=nav id=%s path=%s",item->id,item->path);return PN_CORRUPT;}strcpy(b->info.nav_path,item->path);}
        if(item->cover){if(item->media!=PN_EPUB_IMAGE && item->media!=PN_EPUB_SVG){EPUBDBG("step=resolve result=10 reason=cover_media path=%s",item->path);return PN_CORRUPT;}
            if(b->info.cover_declared && strcmp(b->info.cover_path,item->path)){EPUBDBG("step=resolve result=10 reason=cover_conflict path=%s",item->path);return PN_CORRUPT;}
            strcpy(b->info.cover_path,item->path);b->info.cover_declared=true;}
    }
    // 无标准声明时仅保留明确cover文件名候选，不冒充已声明封面。/ Without a standard declaration retain an explicit cover filename candidate, never a declared cover.
    if(!b->info.cover_declared)for(size_t i=0;i<b->info.manifest_count;i++){
        item_t *item=b->items[i];if(item->missing)continue;const char *slash=strrchr(item->path,'/');const char *base=slash?slash+1:item->path;
        if(item->media==PN_EPUB_IMAGE && (!strcmp(base,"cover.jpg") || !strcmp(base,"cover.jpeg") || !strcmp(base,"cover.png"))){strcpy(b->info.cover_path,item->path);break;}
    }
    if(*p->layout && strcmp(p->layout,"reflowable") && strcmp(p->layout,"pre-paginated")){EPUBDBG("step=resolve result=9 reason=layout layout=%s",p->layout);return PN_UNSUPPORTED;}
    b->info.fixed_layout=b->info.fixed_layout || !strcmp(p->layout,"pre-paginated");
    if(b->missing_count){
        // 汇总所有非spine缺失项后统一从manifest剔除；后续API/snapshot只能看到ZIP中真实存在的资源。
        // Summarize non-spine losses once, then drop them so later APIs and snapshots expose only resources that really exist in the ZIP.
        EPUBW("manifest missing=%d (skipped) first=%s",(int)b->missing_count,b->missing_first);
        size_t kept=0;
        for(size_t i=0;i<b->info.manifest_count;i++){
            item_t *item=b->items[i];
            if(item->missing){pn_free(item);continue;}
            b->items[kept++]=item;
        }
        b->info.manifest_count=kept;
    }
    EPUBDBG("step=spine count=%u manifest=%u version=%u linear=%u ncx=%u nav=%u cover=%u fixed=%u",(unsigned)b->info.spine_count,(unsigned)b->info.manifest_count,b->info.version,(unsigned)linear,(unsigned)(b->info.ncx_path[0]!=0),(unsigned)(b->info.nav_path[0]!=0),(unsigned)(b->info.cover_path[0]!=0),(unsigned)b->info.fixed_layout);
    return PN_OK;
}
static pn_status_t mimetype(pn_zip_t *zip){
    uint32_t index;pn_status_t status=pn_zip_find(zip,"mimetype",&index);
    if(status!=PN_OK){EPUBDBG("step=mimetype file=mimetype result=%d",(int)(status==PN_EMPTY?PN_CORRUPT:status));return status==PN_EMPTY?PN_CORRUPT:status;}
    pn_zip_info_t info;status=pn_zip_info(zip,index,&info);if(status!=PN_OK){EPUBDBG("step=mimetype file=mimetype result=%d",(int)status);return status;}
    const char expected[]="application/epub+zip";
    // 部分打包器压缩mimetype或写数据描述符；ZIP层已验证方法/描述符/长度，仍完整校验实际内容与CRC。/ Some packagers compress mimetype or add a descriptor; ZIP has verified method/descriptor/sizes, and content/CRC are still fully checked.
    if(info.directory || info.local_offset!=0 || info.unpacked!=sizeof expected-1){EPUBDBG("step=mimetype file=mimetype result=%d local=%u size=%u dir=%u",(int)PN_CORRUPT,(unsigned)info.local_offset,(unsigned)info.unpacked,(unsigned)info.directory);return PN_CORRUPT;}
    pn_zip_stream_t stream={0};status=pn_zip_stream_open(zip,index,&stream);uint8_t value[32];size_t used=0;
    while(status==PN_OK){size_t n=0;status=pn_zip_stream_read(&stream,value+used,sizeof value-used,&n);used+=n;}
    if(status==PN_EMPTY)status=pn_zip_stream_verified(&stream) && used==sizeof expected-1 && !memcmp(value,expected,sizeof expected-1)?PN_OK:PN_CORRUPT;
    if(status!=PN_OK)EPUBDBG("step=mimetype file=mimetype result=%d packed=%u size=%u method=%u",(int)status,(unsigned)info.packed,(unsigned)info.unpacked,(unsigned)info.method);
    else EPUBDBG("step=mimetype file=mimetype result=0 size=%u method=%u",(unsigned)info.unpacked,(unsigned)info.method);
    pn_zip_stream_close(&stream);return status;
}
void pn_epub_close(pn_epub_t *epub){
    if(!epub || !epub->impl)return;
    pn_xhtml_cache_close(epub);
    epub_t *b=epub->impl;
    for(size_t i=0;i<b->info.manifest_count;i++)pn_free(b->items[i]);
    for(size_t i=0;i<b->info.spine_count;i++)pn_free(b->spine[i].idref);
    pn_free(b->chapter);pn_free(b->items);pn_free(b->spine);pn_free(b->spine_by_path);pn_free(b);epub->impl=NULL;epub->semantic_store=NULL;epub->source_guard=NULL;epub->source_guard_ctx=NULL;epub->source_compat=NULL;
}
#define ENC "http://www.w3.org/2001/04/xmlenc#|"
#define ENCRYPTION_PATH "META-INF/encryption.xml"
typedef struct {
    epub_t *book;
    unsigned depth, fonts;
    bool method, cipher, reference;
} encryption_t;
static pn_status_t encryption_start(void *ctx,const char *name,const char *const *attrs){
    encryption_t *p=ctx;
    if(attr(attrs,"http://www.w3.org/XML/1998/namespace|base"))return PN_UNSUPPORTED;
    switch(++p->depth){
    case 1: return !strcmp(name,OCF "encryption")?PN_OK:PN_UNSUPPORTED;
    case 2:
        if(strcmp(name,ENC "EncryptedData") || p->fonts>=64)return PN_UNSUPPORTED;
        p->method=p->cipher=p->reference=false;
        return PN_OK;
    case 3:
        if(!strcmp(name,ENC "EncryptionMethod") && !p->method && !p->cipher){
            const char *alg=attr(attrs,"Algorithm");
            if(!alg || strcmp(alg,"http://www.idpf.org/2008/embedding"))return PN_UNSUPPORTED;
            p->method=true;return PN_OK;
        }
        if(!strcmp(name,ENC "CipherData") && p->method && !p->cipher){p->cipher=true;return PN_OK;}
        return PN_UNSUPPORTED;
    case 4:{
        if(strcmp(name,ENC "CipherReference") || !p->cipher || p->reference)return PN_UNSUPPORTED;
        char path[PN_ZIP_PATH_MAX],fragment[PN_RESOURCE_FRAGMENT_MAX];
        pn_status_t s=pn_resource_resolve("mimetype",attr(attrs,"URI"),path,fragment);
        if(s!=PN_OK || *fragment)return PN_UNSUPPORTED;
        bool font=false;
        for(size_t i=0;i<p->book->info.manifest_count;i++){
            item_t *item=p->book->items[i];
            if(strcmp(path,item->path))continue;
            if(item->media!=PN_EPUB_FONT)return PN_UNSUPPORTED;
            font=true;
        }
        if(!font)return PN_UNSUPPORTED;
        p->reference=true;return PN_OK;
    }
    default:return PN_UNSUPPORTED;
    }
}
static pn_status_t encryption_end(void *ctx,const char *name){
    (void)name;encryption_t *p=ctx;
    if(p->depth==2){if(!p->reference)return PN_UNSUPPORTED;p->fonts++;}
    if(p->depth==1 && !p->fonts)return PN_UNSUPPORTED;
    p->depth--;return PN_OK;
}
static pn_status_t encryption_text(void *ctx,const char *bytes,size_t n){
    (void)ctx;
    for(size_t i=0;i<n;i++)if(!strchr(" \r\n\t",bytes[i]))return PN_UNSUPPORTED;
    return PN_OK;
}
static const pn_xml_hooks_t encryption_hooks={encryption_start,encryption_end,encryption_text};
static pn_status_t pn_epub_open_impl(pn_epub_t *epub,pn_pool_t *pool,pn_zip_t *zip,const uint8_t salt[16]){
    if(!epub || epub->impl || !pool || !zip || !zip->impl || !salt)return PN_INVALID;
    EPUBDBG("step=open phase=mimetype");
    pn_status_t status=mimetype(zip);if(status!=PN_OK){EPUBDBG("step=open phase=mimetype result=%d",(int)status);return status;}
    epub_t *b=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,sizeof *b);if(!b)return PN_NO_MEMORY;memset(b,0,sizeof *b);b->pool=pool;b->zip=zip;
    parse_t *p=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,sizeof *p);if(!p){pn_free(b);return PN_NO_MEMORY;}
    *p=(parse_t){.book=b,.container=true};status=parse_xml(p,"META-INF/container.xml",salt);
    if(status==PN_OK && (!p->root || !*b->info.package_path)){EPUBDBG("step=container result=10 root=%u package=0",(unsigned)p->root);status=PN_CORRUPT;}
    EPUBDBG("step=container result=%d package=%s",(int)status,*b->info.package_path?b->info.package_path:"-");
    bool opf=false;
    if(status==PN_OK){*p=(parse_t){.book=b};opf=true;status=parse_xml(p,b->info.package_path,salt);}
    if(opf)EPUBDBG("step=opf file=%s result=%d version=%u manifest=%u spine=%u",b->info.package_path,(int)status,b->info.version,(unsigned)b->info.manifest_count,(unsigned)b->info.spine_count);
    if(status==PN_OK)status=resolve_model(p);
    if(status==PN_OK){
        uint32_t index;status=pn_zip_find(zip,ENCRYPTION_PATH,&index);bool present=status==PN_OK;
        if(status==PN_OK){
            pn_zip_stream_t stream={0};status=pn_zip_stream_open(zip,index,&stream);
            if(status==PN_OK){encryption_t enc={.book=b};pn_xml_input_t in={&stream,stream_read};
                status=pn_xml_parse(pool,&in,&encryption_hooks,&enc,65536,salt);}
            pn_zip_stream_close(&stream);
        }else if(status==PN_EMPTY)status=PN_OK;
        EPUBDBG("step=encryption present=%u result=%d",(unsigned)present,(int)status);
    }
    if(status==PN_OK){status=index_spine(b);if(status!=PN_OK)EPUBDBG("step=index result=%d",(int)status);}
    if(status==PN_OK){pn_zip_info_t current;status=pn_zip_info(zip,0,&current);if(status!=PN_OK)EPUBDBG("step=zip_verify result=%d",(int)status);}
    pn_free(p);
    if(status!=PN_OK){EPUBDBG("step=open result=%d",(int)status);pn_epub_t partial={.impl=b};pn_epub_close(&partial);return status;}
    epub->impl=b;EPUBDBG("step=open result=0 version=%u spine=%u",b->info.version,(unsigned)b->info.spine_count);return PN_OK;
}
pn_status_t pn_epub_open(pn_epub_t *epub,pn_pool_t *pool,pn_zip_t *zip,const uint8_t salt[16]){
    pn_profile_span_t span;pn_profile_begin(&span,pool,"epub.publication");
    pn_status_t status=pn_epub_open_impl(epub,pool,zip,salt);pn_profile_end(&span,status);return status;
}
typedef enum {EJOB_MIME,EJOB_CONTAINER_OPEN,EJOB_CONTAINER_XML,EJOB_PACKAGE_OPEN,EJOB_PACKAGE_XML,EJOB_RESOLVE,EJOB_ENCRYPTION_OPEN,EJOB_ENCRYPTION_XML,EJOB_INDEX,EJOB_VERIFY} epub_job_phase_t;
static const char *epub_job_phase_name(epub_job_phase_t phase){
    static const char *const names[]={"mime","container_open","container_xml","package_open","package_xml","resolve","encryption_open","encryption_xml","index","verify"};
    return phase<=EJOB_VERIFY?names[phase]:"?";
}
typedef struct {
    epub_t *book;parse_t *parse;pn_xml_job_t xml;pn_zip_stream_t stream;
    uint8_t salt[16];epub_job_phase_t phase;encryption_t encryption;
} epub_job_t;
void pn_epub_job_close(pn_epub_job_t *job){
    if(!job || !job->impl)return;
    epub_job_t *j=job->impl;job->impl=NULL;pn_xml_job_close(&j->xml);pn_zip_stream_close(&j->stream);
    pn_epub_t partial={.impl=j->book};pn_epub_close(&partial);pn_free(j->parse);pn_free(j);
}
pn_status_t pn_epub_job_begin(pn_epub_job_t *job,pn_pool_t *pool,pn_zip_t *zip,const uint8_t salt[16]){
    if(!job || !pool || !zip || !zip->impl || !salt)return PN_INVALID;
    if(job->impl)return PN_BUSY;
    uint8_t entropy=0;for(size_t i=0;i<16;i++)entropy|=salt[i];if(!entropy)return PN_INVALID;
    pn_status_t s=pn_zip_validate(zip);if(s!=PN_OK){EPUBDBG("step=job begin result=%d",(int)s);return s;}
    EPUBDBG("step=job begin result=0");
    epub_job_t *j=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,sizeof *j);if(!j)return PN_NO_MEMORY;
    *j=(epub_job_t){0};job->impl=j;memcpy(j->salt,salt,16);
    j->book=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,sizeof *j->book);
    if(j->book)*j->book=(epub_t){.pool=pool,.zip=zip};
    j->parse=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,sizeof *j->parse);
    if(!j->book || !j->parse){pn_epub_job_close(job);return PN_NO_MEMORY;}
    *j->parse=(parse_t){.book=j->book,.container=true};return PN_OK;
}
static pn_status_t epub_job_xml_open(epub_job_t *j,const char *path){
    uint32_t index;pn_status_t s=pn_zip_find(j->book->zip,path,&index);if(s==PN_EMPTY)s=PN_CORRUPT;
    if(s==PN_OK)s=pn_zip_stream_open(j->book->zip,index,&j->stream);
    if(s==PN_OK){pn_xml_input_t input={&j->stream,stream_read};pn_xml_hooks_t hooks={start,end,text};
        s=pn_xml_job_begin(&j->xml,j->book->pool,&input,&hooks,j->parse,32u*1024u*1024u,j->salt);}
    if(s!=PN_OK)EPUBDBG("step=xml file=%s result=%d",path,(int)s);
    return s;
}
pn_status_t pn_epub_job_step(pn_epub_job_t *job,pn_epub_t *epub){
    if(!epub || epub->impl)return PN_INVALID;
    if(!job || !job->impl)return PN_EMPTY;
    pn_status_t s=pn_cancel_checkpoint();if(s!=PN_OK)return s;
    epub_job_t *j=job->impl;s=pn_zip_validate(j->book->zip);
    if(s!=PN_OK){EPUBDBG("step=job phase=%s result=%d",epub_job_phase_name(j->phase),(int)s);pn_epub_job_close(job);return s;}
    epub_job_phase_t started=j->phase;
    switch(j->phase){
    case EJOB_MIME:{
        s=mimetype(j->book->zip);
        if(s==PN_OK)j->phase=EJOB_CONTAINER_OPEN;
        break;
    }
    case EJOB_CONTAINER_OPEN:s=epub_job_xml_open(j,"META-INF/container.xml");if(s==PN_OK)j->phase=EJOB_CONTAINER_XML;break;
    case EJOB_PACKAGE_OPEN:s=epub_job_xml_open(j,j->book->info.package_path);if(s==PN_OK)j->phase=EJOB_PACKAGE_XML;break;
    case EJOB_CONTAINER_XML:case EJOB_PACKAGE_XML:
        s=pn_xml_job_step(&j->xml);
        if(s==PN_BUSY)return s;
        if(s==PN_CANCELLED && j->xml.impl)return s;
        pn_zip_stream_close(&j->stream);
        if(s==PN_OK && j->phase==EJOB_CONTAINER_XML){
            if(!j->parse->root || !*j->book->info.package_path){EPUBDBG("step=container result=10 root=%u package=0",(unsigned)j->parse->root);s=PN_CORRUPT;}
            else{EPUBDBG("step=container result=0 package=%s",j->book->info.package_path);*j->parse=(parse_t){.book=j->book};j->phase=EJOB_PACKAGE_OPEN;}
        }else if(s==PN_OK){
            EPUBDBG("step=opf file=%s result=0 version=%u manifest=%u spine=%u",j->book->info.package_path,j->book->info.version,(unsigned)j->book->info.manifest_count,(unsigned)j->book->info.spine_count);
            j->phase=EJOB_RESOLVE;
        }else if(s!=PN_OK){
            if(started==EJOB_CONTAINER_XML)EPUBDBG("step=container result=%d",(int)s);
            else EPUBDBG("step=opf file=%s result=%d",j->book->info.package_path,(int)s);
        }
        break;
    case EJOB_RESOLVE:s=resolve_model(j->parse);if(s==PN_OK)j->phase=EJOB_ENCRYPTION_OPEN;break;
    case EJOB_ENCRYPTION_OPEN:{
        uint32_t index;s=pn_zip_find(j->book->zip,ENCRYPTION_PATH,&index);
        if(s==PN_EMPTY){s=PN_OK;j->phase=EJOB_INDEX;EPUBDBG("step=encryption present=0 result=0");break;}
        if(s==PN_OK)s=pn_zip_stream_open(j->book->zip,index,&j->stream);
        if(s==PN_OK){pn_xml_input_t in={&j->stream,stream_read};j->encryption.book=j->book;
            s=pn_xml_job_begin(&j->xml,j->book->pool,&in,&encryption_hooks,&j->encryption,65536,j->salt);}
        if(s==PN_OK)j->phase=EJOB_ENCRYPTION_XML;
        if(s!=PN_OK)EPUBDBG("step=encryption present=1 result=%d",(int)s);
        break;
    }
    case EJOB_ENCRYPTION_XML:
        s=pn_xml_job_step(&j->xml);
        if(s==PN_BUSY || (s==PN_CANCELLED && j->xml.impl))return s;
        pn_zip_stream_close(&j->stream);
        if(s==PN_OK)j->phase=EJOB_INDEX;
        EPUBDBG("step=encryption present=1 result=%d",(int)s);
        break;
    case EJOB_INDEX:s=index_spine(j->book);if(s==PN_OK){EPUBDBG("step=index result=0");j->phase=EJOB_VERIFY;}break;
    case EJOB_VERIFY:{
        pn_zip_info_t current;s=pn_zip_info(j->book->zip,0,&current);
        if(s==PN_OK){EPUBDBG("step=job phase=verify result=0 spine=%u",(unsigned)j->book->info.spine_count);epub->impl=j->book;j->book=NULL;pn_epub_job_close(job);return PN_OK;}break;
    }
    }
    if(s!=PN_OK){EPUBDBG("step=job phase=%s result=%d",epub_job_phase_name(started),(int)s);pn_epub_job_close(job);return s;}return PN_BUSY;
}
static pn_status_t validate(pn_epub_t *epub,epub_t **book){
    if(!epub || !epub->impl)return PN_INVALID;
    epub_t *b=epub->impl;pn_status_t status=pn_zip_validate(b->zip);
    if(status==PN_OK)*book=b;
    return status;
}
#include "pn_epub_snapshot.inc"
pn_status_t pn_epub_info(pn_epub_t *epub,pn_epub_info_t *out){
    if(!out)return PN_INVALID;
    epub_t *b;pn_status_t status=validate(epub,&b);if(status==PN_OK)*out=b->info;return status;
}
pn_status_t pn_epub_spine(pn_epub_t *epub,size_t index,pn_epub_item_t *out){
    if(!out)return PN_INVALID;
    epub_t *b;pn_status_t status=validate(epub,&b);if(status!=PN_OK)return status;
    if(index>=b->info.spine_count)return PN_EMPTY;
    spine_t *spine=&b->spine[index];item_t *item=spine->item;pn_epub_item_t result={.zip_index=item->index,.unpacked=item->unpacked,.media=item->media,.linear=spine->linear};
    strcpy(result.id,item->id);strcpy(result.path,item->path);*out=result;return PN_OK;
}
pn_status_t pn_epub_manifest(pn_epub_t *epub,size_t index,pn_epub_item_t *out){
    if(!out)return PN_INVALID;
    epub_t *b;pn_status_t s=validate(epub,&b);if(s!=PN_OK)return s;if(index>=b->info.manifest_count)return PN_EMPTY;
    item_t *item=b->items[index];pn_epub_item_t result={.zip_index=item->index,.unpacked=item->unpacked,.media=item->media};
    strcpy(result.id,item->id);strcpy(result.path,item->path);*out=result;return PN_OK;
}
pn_status_t pn_epub_spine_find(pn_epub_t *epub,const char *path,size_t *index){
    if(!path || !index)return PN_INVALID;
    epub_t *b;pn_status_t status=validate(epub,&b);if(status!=PN_OK)return status;
    // 路径在OPF/ZIP完整验证后已常驻，复用原索引数组；每次仍验证源，命中不反复读中央目录名称。/ Paths already reside after full OPF/ZIP validation; reuse the original index array, validating the source on every call without rereading central names on hits.
    size_t lo=0,hi=b->info.spine_count;
    while(lo<hi){size_t mid=lo+(hi-lo)/2;if(strcmp(b->spine[b->spine_by_path[mid]].item->path,path)<0)lo=mid+1;else hi=mid;}
    if(lo<b->info.spine_count && !strcmp(b->spine[b->spine_by_path[lo]].item->path,path)){*index=b->spine_by_path[lo];return PN_OK;}
    // 未命中保留原路径合法性/非章节资源及IO错误语义，失败不改输出。/ Misses retain original path validation, non-spine and IO error semantics, preserving output on failure.
    uint32_t zip_index;status=pn_zip_find(b->zip,path,&zip_index);return status==PN_OK?PN_EMPTY:status;
}
bool pn_epub_svg_spine(pn_epub_t *epub,const char *path){
    epub_t *b=epub?epub->impl:NULL;size_t index;
    return b && b->has_svg_spine && pn_epub_spine_find(epub,path,&index)==PN_OK && b->spine[index].item->media==PN_EPUB_SVG;
}
pn_status_t pn_epub_resource_open(pn_epub_t *epub,const char *path,pn_zip_stream_t *stream){
    if(!path || !stream)return PN_INVALID;
    epub_t *b;pn_status_t status=validate(epub,&b);if(status!=PN_OK)return status;
    if(absent_known(b,path))return PN_EMPTY;
    uint32_t index;status=pn_zip_find(b->zip,path,&index);
    if(status==PN_EMPTY)status=pn_zip_find_ci(b->zip,path,&index);
    if(status==PN_EMPTY){
        // 同一缺失资源可能被数千章引用；每会话只警告一次，避免串口日志拖慢整书索引。
        // One missing resource may be referenced by thousands of chapters; warn once per session so UART logs cannot slow a full index.
        if(absent_add(b,path))EPUBW("resource missing file=%s (skipped)",path);
        return PN_EMPTY;
    }
    if(status!=PN_OK)return status;
    return pn_zip_stream_open(b->zip,index,stream);
}
pn_status_t pn_epub_resource_probe(pn_epub_t *epub,const char *path){
    if(!path)return PN_INVALID;
    epub_t *b;pn_status_t status=validate(epub,&b);if(status!=PN_OK)return status;
    if(absent_known(b,path))return PN_EMPTY;
    uint32_t index;status=pn_zip_find(b->zip,path,&index);
    if(status==PN_EMPTY)status=pn_zip_find_ci(b->zip,path,&index);
    if(status==PN_EMPTY && absent_add(b,path))EPUBW("resource missing file=%s (skipped)",path);
    return status;
}
pn_status_t pn_epub_chapter_open(pn_epub_t *epub,const char *path,pn_epub_chapter_input_t *input){
    if(!path || !input || strlen(path)>=PN_ZIP_PATH_MAX)return PN_INVALID;
    if(input->epub || input->stream.impl || input->bytes)return PN_BUSY;
    epub_t *b;pn_status_t status=validate(epub,&b);if(status!=PN_OK){EPUBDBG("step=chapter_open file=%s result=%d",path,(int)status);return status;}
    *input=(pn_epub_chapter_input_t){.epub=epub};
    if(b->chapter && !strcmp(b->chapter_path,path)){
        input->bytes=b->chapter;input->size=b->chapter_size;b->chapter_borrows++;return PN_OK;
    }
    uint32_t index;pn_zip_info_t info;
    status=pn_zip_find(b->zip,path,&index);if(status==PN_OK)status=pn_zip_info(b->zip,index,&info);
    if(status!=PN_OK){EPUBDBG("step=chapter_open file=%s result=%d",path,(int)status);return status;}
    bool cache=info.unpacked && info.unpacked<=128u*1024u && !b->chapter_borrows;
    uint8_t *bytes=NULL;
    if(cache){pn_free(b->chapter);b->chapter=NULL;b->chapter_size=0;b->chapter_path[0]=0;bytes=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,(size_t)info.unpacked);}
    status=pn_zip_stream_open(b->zip,index,&input->stream);
    if(status==PN_NO_MEMORY && bytes){pn_free(bytes);bytes=NULL;status=pn_zip_stream_open(b->zip,index,&input->stream);}
    if(status!=PN_OK){EPUBDBG("step=chapter_open file=%s result=%d",path,(int)status);pn_free(bytes);return status;}
    if(!bytes)return PN_OK;
    size_t total=0;
    while(status==PN_OK){
        uint8_t tail;size_t n=0;size_t room=(size_t)info.unpacked-total;
        status=pn_zip_stream_read(&input->stream,room?bytes+total:&tail,room?room:1,&n);
        if(!room && n){status=PN_CORRUPT;break;}
        total+=n;
    }
    bool verified=status==PN_EMPTY && total==info.unpacked && pn_zip_stream_verified(&input->stream);
    pn_zip_stream_close(&input->stream);
    if(!verified){status=status==PN_EMPTY?PN_CORRUPT:status;EPUBDBG("step=chapter_open file=%s result=%d size=%u total=%u",path,(int)status,(unsigned)info.unpacked,(unsigned)total);pn_free(bytes);return status;}
    b->chapter=bytes;b->chapter_size=total;strcpy(b->chapter_path,path);b->chapter_borrows=1;
    input->bytes=bytes;input->size=total;return PN_OK;
}
pn_status_t pn_epub_chapter_read(void *ctx,uint8_t *out,size_t capacity,size_t *size){
    pn_epub_chapter_input_t *input=ctx;
    if(!input || !input->epub || !out || !capacity || !size)return PN_INVALID;
    *size=0;epub_t *b;pn_status_t status=validate(input->epub,&b);if(status!=PN_OK)return status;
    if(!input->bytes)return pn_zip_stream_read(&input->stream,out,capacity,size);
    if(input->offset>input->size)return PN_INVALID;
    size_t remain=input->size-input->offset;if(!remain)return PN_EMPTY;
    if(capacity>remain)capacity=remain;
    memcpy(out,input->bytes+input->offset,capacity);input->offset+=capacity;*size=capacity;return PN_OK;
}
void pn_epub_chapter_close(pn_epub_chapter_input_t *input){
    if(!input)return;
    if(input->bytes && input->epub && input->epub->impl){epub_t *b=input->epub->impl;if(b->chapter_borrows)b->chapter_borrows--;}
    pn_zip_stream_close(&input->stream);memset(input,0,sizeof *input);
}
