import io

P = r'D:\deepseek\pn_port\components\pn_reader\pn_epub_app.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = ('        if(!r->publication.impl)s=pn_epub_job_begin(&r->publication,r->app->pool,'
       '&r->app->zip,r->app->salt);\n'
       '        if(s==PN_OK)s=pn_epub_job_step(&r->publication,&r->app->epub);')

new = ('        if(!r->publication.impl)s=pn_epub_job_begin(&r->publication,r->app->pool,'
       '&r->app->zip,r->app->salt);\n'
       '        ESP_LOGW("EPUBDBG","begin=%d impl=%p",(int)s,(void*)r->publication.impl);\n'
       '        if(s==PN_OK)s=pn_epub_job_step(&r->publication,&r->app->epub);\n'
       '        ESP_LOGW("EPUBDBG","step=%d",(int)s);')

if 'EPUBDBG' not in s:
    if old not in s:
        raise SystemExit('anchor not found')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('caller logging added')
else:
    print('already has EPUBDBG')
