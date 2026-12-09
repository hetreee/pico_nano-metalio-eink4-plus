import io

P = r'D:\deepseek\pn_port\components\pn_format\pn_epub.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = '    epub_job_t *j=job->impl;s=pn_zip_validate(j->book->zip);'
log = '    epub_job_t *j=job->impl;ESP_LOGW("EPUBDBG","phase=%d",(int)j->phase);s=pn_zip_validate(j->book->zip);'

if 'EPUBDBG' not in s:
    if anchor not in s:
        raise SystemExit('anchor not found')
    s = s.replace(anchor, log, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('epub phase log added')
else:
    print('already')
