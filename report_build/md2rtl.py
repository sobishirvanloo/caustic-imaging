#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
md2rtl.py — تبدیل گزارش Markdown فارسی به HTML راست‌چین آمادهٔ چاپ PDF.

قواعد:
  * محتوا دست‌نخورده می‌ماند؛ فقط چیدمان (RTL)، فونت، و ارقام فارسی در متن.
  * بلوک‌های کد و کد درون‌خطی همیشه LTR می‌مانند.
  * شناسه‌ها، نسخه‌ها، CVE، UUID و URL هرگز تغییر نمی‌کنند.
"""
import re, sys, html, json

# ---------------------------------------------------------------- ارقام فارسی
KEEP = [
    r'https?://[^\s)>\]"]+',                       # URL
    r'CVE-\d{4}-\d{4,}',                           # CVE
    r'[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}',  # UUID
    r'\d+(?:\.\d+){2,}',                           # نسخه  3.3.1 / 2018.3.1017
    r'\bF-\d+\b',                                  # شناسهٔ یافته
]
KEEP_RE = re.compile('|'.join('(?:%s)' % p for p in KEEP))
FA = str.maketrans('0123456789', '۰۱۲۳۴۵۶۷۸۹')

def fa_digits(txt: str) -> str:
    """ارقام لاتین متن آزاد را فارسی می‌کند، ولی شناسه‌ها را دست نمی‌زند."""
    out, pos = [], 0
    for m in KEEP_RE.finditer(txt):
        out.append(_conv(txt[pos:m.start()]))
        out.append(m.group(0))          # محافظت‌شده: عیناً
        pos = m.end()
    out.append(_conv(txt[pos:]))
    return ''.join(out)

def _conv(seg: str) -> str:
    def repl(m):
        pre  = seg[m.start()-1] if m.start() > 0 else ' '
        post = seg[m.end()] if m.end() < len(seg) else ' '
        if pre in 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-/:' or \
           post in 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-:':
            return m.group(0)           # بخشی از شناسه است
        return m.group(0).translate(FA)
    return re.sub(r'\d+', repl, seg)

# ---------------------------------------------------------------- inline
def inline(s: str, convert_digits=True) -> str:
    """markdown درون‌خطی → HTML. کد درون‌خطی محافظت می‌شود."""
    stash = []
    def keep_code(m):
        stash.append('<code>%s</code>' % html.escape(m.group(1), quote=False))
        return '\x00%d\x00' % (len(stash) - 1)

    s = re.sub(r'`([^`]+)`', keep_code, s)
    s = html.escape(s, quote=False)
    if convert_digits:
        s = fa_digits(s)
    s = re.sub(r'\*\*(.+?)\*\*', r'<strong>\1</strong>', s)
    s = re.sub(r'(?<![\w*])\*([^*\n]+)\*(?![\w*])', r'<em>\1</em>', s)
    s = re.sub(r'\[([^\]]+)\]\(([^)]+)\)', r'<a href="\2">\1</a>', s)
    s = re.sub(r'\x00(\d+)\x00', lambda m: stash[int(m.group(1))], s)
    return s

# ---------------------------------------------------------------- helpers
def slug(txt, n):
    return 's%d' % n

SEV = {
    'بحرانی': 'sev-crit', 'بالا': 'sev-high', 'متوسط‑بالا': 'sev-high',
    'متوسط': 'sev-med', 'کم': 'sev-low', 'کم/اطلاعاتی': 'sev-low',
}

def render_table(rows, n):
    head = [c for c in rows[0]]
    body = rows[2:]
    out = ['<table class="t">']
    out.append('<thead><tr>' + ''.join('<th>%s</th>' % inline(c) for c in head) + '</tr></thead>')
    out.append('<tbody>')
    for r in body:
        cells = []
        for i, c in enumerate(r):
            cls = ''
            if i == 0:
                cls = ' class="idcol"'
            cells.append('<td%s>%s</td>' % (cls, inline(c)))
        out.append('<tr>' + ''.join(cells) + '</tr>')
    out.append('</tbody></table>')
    return '\n'.join(out)

def split_row(line):
    # \| داخل جدول = لولهٔ واقعی
    line = line.strip()
    line = line.replace('\\|', '\x01')
    if line.startswith('|'): line = line[1:]
    if line.endswith('|'):   line = line[:-1]
    cells = [c.strip().replace('\x01', '|') for c in line.split('|')]
    return cells

# ---------------------------------------------------------------- main parse
def convert(md: str, title_page: dict):
    lines = md.split('\n')
    body, toc = [], []
    i, n, h1done = 0, 0, False

    def hlevel(l):
        m = re.match(r'^(#{1,6})\s+(.*)$', l)
        return (len(m.group(1)), m.group(2).strip()) if m else (0, None)

    while i < len(lines):
        ln = lines[i]

        # ---- code fence
        if ln.strip().startswith('```'):
            lang = ln.strip()[3:].strip()
            buf, i = [], i + 1
            while i < len(lines) and not lines[i].strip().startswith('```'):
                buf.append(lines[i]); i += 1
            i += 1
            cls = 'code' + (' code-' + lang if lang else '')
            body.append('<pre class="%s" dir="ltr">%s</pre>' %
                        (cls, html.escape('\n'.join(buf), quote=False)))
            continue

        # ---- table
        if '|' in ln and i + 1 < len(lines) and re.match(r'^\s*\|?\s*:?-{2,}', lines[i+1]):
            rows = [split_row(ln)]
            i += 1
            rows.append(split_row(lines[i])); i += 1
            while i < len(lines) and '|' in lines[i] and lines[i].strip():
                rows.append(split_row(lines[i])); i += 1
            n += 1
            body.append(render_table(rows, n))
            continue

        # ---- heading
        lv, txt = hlevel(ln)
        if lv:
            i += 1
            if lv == 1 and not h1done:
                h1done = True
                continue                      # عنوان در جلد آمده
            n += 1
            sid = slug(txt, n)
            clean = re.sub(r'[*`]', '', txt)
            if lv == 2:
                toc.append((2, sid, fa_digits(clean)))
                body.append('<h2 id="%s">%s</h2>' % (sid, inline(txt)))
            elif lv == 3:
                toc.append((3, sid, fa_digits(clean)))
                body.append('<h3 id="%s">%s</h3>' % (sid, inline(txt)))
            else:
                body.append('<h4 id="%s">%s</h4>' % (sid, inline(txt)))
            continue

        # ---- hr
        if re.match(r'^\s*---+\s*$', ln):
            i += 1; body.append(''); continue

        # ---- blockquote
        if ln.startswith('>'):
            buf = []
            while i < len(lines) and lines[i].startswith('>'):
                buf.append(lines[i].lstrip('>').strip()); i += 1
            body.append('<div class="quote">%s</div>' %
                        inline(' '.join(x for x in buf if x)))
            continue

        # ---- list
        m = re.match(r'^(\s*)([-*]|\d+\.)\s+(.*)$', ln)
        if m:
            ordered = bool(re.match(r'\d+\.', m.group(2)))
            tag = 'ol' if ordered else 'ul'
            items = []
            while i < len(lines):
                mm = re.match(r'^(\s*)([-*]|\d+\.)\s+(.*)$', lines[i])
                if mm and len(mm.group(1)) <= len(m.group(1)) + 1:
                    items.append(mm.group(3)); i += 1
                elif lines[i].startswith('   ') and lines[i].strip() and items:
                    items[-1] += ' ' + lines[i].strip(); i += 1
                else:
                    break
            body.append('<%s>%s</%s>' % (tag, ''.join('<li>%s</li>' % inline(x) for x in items), tag))
            continue

        # ---- blank / paragraph
        if not ln.strip():
            i += 1; continue
        buf = []
        while i < len(lines) and lines[i].strip() and \
              not lines[i].startswith('#') and not lines[i].strip().startswith('```') \
              and not lines[i].startswith('>') and not re.match(r'^\s*---+\s*$', lines[i]) \
              and not re.match(r'^\s*([-*]|\d+\.)\s+', lines[i]) \
              and not ('|' in lines[i] and i + 1 < len(lines) and re.match(r'^\s*\|?\s*:?-{2,}', lines[i+1])):
            buf.append(lines[i]); i += 1
        para = ' '.join(x.strip() for x in buf)
        cls = 'lead' if para.startswith('هستهٔ مشکل') else ''
        body.append('<p class="%s">%s</p>' % (cls, inline(para)))

    # ---- TOC
    t = ['<div class="toc">', '<div class="toc-h">فهرست</div>']
    for lv, sid, txt in toc:
        if lv == 2:
            t.append('<div class="te"><a href="#%s"><b>%s</b></a></div>' % (sid, txt))
        else:
            t.append('<div class="te te3"><a href="#%s">%s</a></div>' % (sid, txt))
    t.append('</div>')

    # ---- cover
    c = ['<div class="cover">',
         '<div class="kicker">گزارش ارزیابی امنیتی — محرمانه</div>',
         '<h1>%s</h1>' % inline(title_page['title']),
         '<div class="rule"></div>',
         '<div class="sub">%s</div>' % inline(title_page['target']),
         '<div class="sub sub2">%s</div>' % inline(title_page['sub']),
         '<div class="meta">%s</div>' % '<br>'.join(inline(x) for x in title_page['meta']),
         '</div>']
    return '\n'.join(c + t + body)


CSS = r"""
@font-face{font-family:"Vazir";src:url("assets/vazir/Vazirmatn-Light.woff2") format("woff2");font-weight:300;}
@font-face{font-family:"Vazir";src:url("assets/vazir/Vazirmatn-Regular.woff2") format("woff2");font-weight:400;}
@font-face{font-family:"Vazir";src:url("assets/vazir/Vazirmatn-Medium.woff2") format("woff2");font-weight:500;}
@font-face{font-family:"Vazir";src:url("assets/vazir/Vazirmatn-Bold.woff2") format("woff2");font-weight:700;}
@page{size:A4;margin:16mm 14mm 15mm 14mm;}
html{-webkit-print-color-adjust:exact;}
body{font-family:"Vazir",sans-serif;font-size:10.1pt;line-height:1.95;text-align:justify;
     color:#1a1a1a;direction:rtl;unicode-bidi:embed;}
p{margin:0 0 6pt 0;}
b,strong{color:#0d2f30;font-weight:700;}
a{color:#1F6F6B;text-decoration:none;}

h1{font-size:20pt;line-height:1.5;color:#0F3D3E;margin:0 0 6pt 0;font-weight:700;}
h2{font-size:14pt;color:#0F3D3E;margin:22pt 0 8pt 0;padding:6pt 10pt 6pt 0;
   border-right:5pt solid #1F6F6B;background:#f2f7f6;font-weight:700;
   break-after:avoid;page-break-after:avoid;}
h3{font-size:11.6pt;color:#1F6F6B;margin:16pt 0 6pt 0;padding-right:8pt;
   border-right:3pt solid #9fc3c0;font-weight:700;break-after:avoid;page-break-after:avoid;}
h4{font-size:10.4pt;color:#245c58;margin:11pt 0 4pt 0;font-weight:700;
   break-after:avoid;page-break-after:avoid;}

ul,ol{margin:0 0 7pt 0;padding-right:18pt;padding-left:0;}
li{margin-bottom:3pt;}

/* --- کد: همیشه چپ‌به‌راست --- */
pre{direction:ltr;text-align:left;font-family:"DejaVu Sans Mono",monospace;font-size:7.7pt;
    line-height:1.42;background:#f8f8f5;border:0.6pt solid #d8d8d0;border-right:3pt solid #b9c9c7;
    border-radius:2pt;padding:6pt 8pt;margin:7pt 0;white-space:pre-wrap;
    word-wrap:break-word;unicode-bidi:embed;break-inside:avoid;}
pre.code-bash,pre.code-sh{background:#f6f8f7;}
code{font-family:"DejaVu Sans Mono",monospace;font-size:8.7pt;background:#f0f1ec;
     padding:0 2.5pt;border-radius:2pt;direction:ltr;unicode-bidi:embed;white-space:pre-wrap;}

/* --- جدول --- */
table.t{border-collapse:collapse;width:100%;font-size:8.5pt;margin:8pt 0 11pt 0;
        direction:rtl;break-inside:auto;}
table.t th,table.t td{border:0.6pt solid #9bb3b1;padding:3pt 4pt;text-align:right;
        vertical-align:top;line-height:1.6;}
table.t th{background:#e6efee;font-weight:700;color:#0F3D3E;text-align:center;}
table.t td.idcol{text-align:center;font-weight:700;white-space:nowrap;}
table.t tr:nth-child(even) td{background:#fafafa;}
table.t tr{break-inside:avoid;}
table.t code{font-size:8pt;}

/* --- نقل‌قول / جعبه --- */
.quote{background:#f4f6f9;border-right:4pt solid #3B6EA5;padding:7pt 10pt;margin:9pt 0;
       font-size:9.8pt;break-inside:avoid;}
p.lead{font-size:10.4pt;}

/* --- جلد --- */
.cover{text-align:center;page-break-after:always;padding-top:34mm;}
.cover .kicker{font-size:10pt;color:#1F6F6B;letter-spacing:.5pt;margin-bottom:12mm;font-weight:500;}
.cover h1{font-size:23pt;line-height:1.5;border:none;background:none;}
.cover .sub{font-size:12.5pt;color:#2b2b2b;margin:7mm 0 2mm 0;line-height:1.8;}
.cover .sub2{font-size:10.6pt;color:#3c3c3c;margin-top:9mm;}
.cover .meta{font-size:9.4pt;color:#666;margin-top:24mm;line-height:2.1;}
.cover .rule{width:52mm;height:2pt;background:#1F6F6B;margin:8mm auto;}

/* --- فهرست --- */
.toc{page-break-after:always;}
.toc-h{font-size:16pt;color:#0F3D3E;font-weight:700;margin-bottom:9mm;
       border-bottom:1pt solid #cfd8d6;padding-bottom:4pt;}
.toc .te{margin:0 0 5pt 0;font-size:10pt;line-height:1.5;}
.toc .te3{margin-right:16pt;font-size:9.2pt;color:#3b3b3b;}
hr{border:none;border-top:0.6pt solid #cfd8d6;margin:11pt 0;}
"""

def build(md_path, out_path, title_page):
    md = open(md_path, encoding='utf-8').read()
    doc = convert(md, title_page)
    html_doc = f"""<!DOCTYPE html>
<html lang="fa" dir="rtl">
<head>
<meta charset="utf-8">
<title>{html.escape(title_page['title'])}</title>
<style>{CSS}</style>
</head>
<body>
{doc}
</body>
</html>"""
    open(out_path, 'w', encoding='utf-8').write(html_doc)
    print("wrote", out_path, len(html_doc), "chars")

if __name__ == '__main__':
    build(sys.argv[1], sys.argv[2], json.load(open(sys.argv[3], encoding='utf-8')))
