/*
 * SPDX-License-Identifier: Apache-2.0
 * 中文：出版物图片资源到通用PNG/JPEG解码器，借用出版物和pool。
 * English: publication image resources to shared PNG/JPEG decoding, borrowing publication and pool.
 * 冻结：绘制成功必须包含ZIP资源CRC；不写封面缓存或阅读位置。
 * Frozen: draw success includes ZIP resource CRC; no cover-cache or reading-position writes.
 */
#pragma once
#include "pn_epub.h"
#include "pn_image.h"
typedef struct {
    pn_zip_stream_t stream; ///< 借用中的原书资源 / Borrowed publication resource
    pn_image_job_t decoder; ///< 借用流与私有画布，活动期间不能移动 / Borrows stream and private frame; must not move while active
} pn_epub_image_job_t;
/// 在私有画布上开始可继续的 PNG/JPEG 绘制。 / Start resumable PNG/JPEG drawing into a private frame.
pn_status_t pn_epub_image_job_begin(pn_epub_image_job_t *,pn_pool_t *,pn_epub_t *,const char *,pn_frame_t *,pn_image_rect_t);
/// 分步读取，只有图像和 ZIP 均验证结束才返回成功。 / Advance until both the image and ZIP EOF are verified.
pn_status_t pn_epub_image_job_step(pn_epub_image_job_t *);
/// 放弃解码器与资源流。 / Release the decoder and resource stream.
void pn_epub_image_job_close(pn_epub_image_job_t *);
/// 按清单确认的独立 SVG 正文，读取边界或绘制静态图；验证全部 XML 和 ZIP CRC。/ Measure or paint a declared SVG chapter, validating its XML and ZIP CRC.
pn_status_t pn_epub_svg_page(pn_pool_t *,pn_epub_t *,const char *,const uint8_t[16],pn_frame_t *,pn_image_rect_t,pn_image_info_t *);
/// 仅验证图片头，不能作完整资源验收。/ Verify image headers only, not full-resource acceptance.
pn_status_t pn_epub_image_probe(pn_pool_t *pool,pn_epub_t *epub,const char *path,pn_image_info_t *info);
/// 图片及ZIP验证EOF后才成功；错误info不变，暂定帧不可呈现。
/// Succeed only after image and ZIP verified EOF; errors preserve info and prohibit provisional-frame presentation.
pn_status_t pn_epub_image_draw(pn_pool_t *pool,pn_epub_t *epub,const char *path,pn_frame_t *frame,pn_image_rect_t rect,pn_image_info_t *info);
