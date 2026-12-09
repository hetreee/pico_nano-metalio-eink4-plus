/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t opening; ///< 外层引号类型 / Outer delimiter type
    unsigned depth; ///< 同类弯引号的嵌套深度 / Nesting depth of matching curly quotes
} pn_quote_pair_t;

/// 弯引号独立定向；直引号紧贴拉丁字母或数字时不作为起点（如英寸）。/ Curly openers are directional; straight marks immediately after Latin letters or digits do not open a quote, as in inches.
static inline bool pn_quote_pair_open(pn_quote_pair_t *pair,uint32_t cp,uint32_t previous){
    bool latin=(previous>='a' && previous<='z') || (previous>='A' && previous<='Z') ||
        (previous>='0' && previous<='9');
    if(cp!=0x201cu && (cp!='"' || latin))return false;
    *pair=(pn_quote_pair_t){cp,1};
    return true;
}

/// 两种双引号都在配对后产生引文，保留原字符和字节位置。/ Both double-quote forms yield a span after pairing, retaining characters and source positions.
static inline bool pn_quote_pair_close(pn_quote_pair_t *pair,uint32_t cp){
    if(pair->opening=='"'){
        if(cp=='"'){pair->depth=0;return true;}
        return false;
    }
    if(cp==0x201cu)pair->depth++;
    return cp==0x201du && --pair->depth==0;
}
