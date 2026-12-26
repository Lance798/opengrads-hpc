"""What mkdocs.yml and mkdocs.zh.yml share: pictures, the gallery, sample data, the release notes, and colors for GrADS code."""
import html
import io
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile

from markdown.extensions import toc
from mkdocs.structure.files import File
from pygments import lexers
from pygments.lexer import RegexLexer, bygroups
from pygments.token import Comment, Keyword, Name, Number, Operator, String, Text

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import check  # noqa: E402

ROOT = HERE.parent
VERSION = (ROOT/'release/VERSION').read_text().strip()
GITHUB = 'https://github.com/Lance798/opengrads-hpc'
COMMANDS = ('open sdfopen xdfopen bpopen d display set define undefine modify draw c clear cc x reset reinit q query run '
            'gxprint printim animate undo quit close enable disable history repeat exec fwrite sdfwrite help swap collect').split()


class GradsLexer(RegexLexer):
    """Commands as typed at the prompt, and scripts."""
    name = 'GrADS'
    aliases = ['grads', 'gs']
    tokens = {'root': [
        (r'(?m)^\*.*$', Comment.Single),
        (r'(?m)^(\s*)(draw)(\s+)(title|xlab|ylab|string)\b(.*)$', bygroups(Text, Keyword, Text, Text, String)),
        (r"'[^'\n]*'|\"[^\"\n]*\"", String),
        (r'(?m)^(\s*)(%s)\b' % '|'.join(COMMANDS), bygroups(Text, Keyword)),
        (r'(?m)^(\s*)(if|else|endif|while|endwhile|function|return|say|prompt|pull|break|continue)\b', bygroups(Text, Keyword)),
        (r'[A-Za-z_][\w.]*(?=\()', Name.Function),
        (r'\b\d+(\.\d*)?([eE][-+]?\d+)?\b|\.\d+\b', Number),
        (r'[-+*/=<>&|!]', Operator),
        (r'[A-Za-z_][\w.]*', Text),
        (r'\s+|.', Text),
    ]}


lexers.LEXERS['GradsLexer'] = (__name__, 'GrADS', ('grads', 'gs'), ('*.gs',), ())
lexers._lexer_cache['GrADS'] = GradsLexer


def samples():
    """The data that the examples use, as samples.zip, and the runs of VVMex, as vvmex-samples.zip."""
    with tempfile.TemporaryDirectory() as folder:
        subprocess.run([sys.executable, str(HERE/'samples/make.py'), folder], check=True, stdout=subprocess.DEVNULL)
        archives = []
        for depth in 1, 2:
            data = io.BytesIO()
            with zipfile.ZipFile(data, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
                for path in sorted(Path(folder).glob('/'.join('*'*depth))):
                    if path.is_file():
                        archive.write(path, 'opengrads-samples/'+str(path.relative_to(folder)))
            archives.append(data.getvalue())
        return archives


def release_notes(chinese):
    """docs/RELEASE_NOTES.md as a page: links into docs/ go to GitHub."""
    text = (ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8')
    text = re.sub(r'\n<!--.*?-->\n', '\n', text)
    text = re.sub(r'\]\((?!https?:|#)([^)\s]+)\)', r'](%s/blob/v%s/docs/\1)' % (GITHUB, VERSION), text).replace('/docs/../', '/')
    text = re.sub(r'(?m)^## opengrads-hpc (\S+)$', r'## \1', text)
    head = ('# 版本說明\n\n每一版更新了什麼，新的在最前面（英文）。下載在 [GitHub releases](%s/releases)。\n\n' if chinese else
            '# Release notes\n\nWhat each version brought, the newest first. Downloads are under [GitHub releases](%s/releases).\n\n')
    return '---\nsearch:\n  boost: 0.1\n---\n\n'+head % GITHUB+text        # the other pages explain


def menu(items):
    """The names of the pages in a menu, in this order."""
    for item in items:
        if isinstance(item, dict):
            for inside in item.values():
                yield from menu([inside] if isinstance(inside, str) else inside)
        else:
            yield item[:-3]


def examples(language, nav):
    """Pictures that commands on the pages draw, page by page: (page, its title, [(session, picture), ...])."""
    groups, start = [], []
    for name in menu(nav):
        path = HERE/language/(name+'.md')
        if name == 'compare' or not path.exists():       # its pictures come from two programs
            continue
        text = path.read_text(encoding='utf-8')
        found = [(session, picture) for session in check.sessions(name, text) if session.commands for picture in session.pictures]
        if name == 'index':                              # that of the start page is with the first plots
            start = found
            continue
        if name == 'quickstart':
            found = start+found
        if found:
            groups.append((name, re.search(r'(?m)^# (.*)$', text)[1], found))
    return groups


def anchor(heading):
    """The place on the page that explains a picture."""
    given = re.search(r'\{#([\w-]+)', heading)
    return '#'+(given[1] if given else toc.slugify(re.sub(r'<[^>]*>|\{.*?\}', '', heading), '-')) if heading else ''


def gallery(language, nav):
    """The page with all pictures, and one for each of them with its commands: {name: text}."""
    chinese, pages = language == 'zh', {}
    text = ('# 圖庫\n\n點一張圖，就看得到畫出它的指令。指令可以直接複製，搭配[範例檔](samples.zip)執行。\n' if chinese else
            '# Gallery\n\nClick a picture to see the commands that draw it. They can be copied and run with the\n[sample files](samples.zip).\n')
    hint, none = (('用指令或文字篩選，例如 barb 或 aave', '沒有符合的圖。') if chinese else
                  ('Filter by a command or a word, such as barb or aave', 'No picture has all of these words.'))
    text += '\n<p class="filter" hidden><input type="search" id="gallery-filter" placeholder="%s" aria-label="%s"></p>\n' % (hint, hint)
    text += '\n<p id="gallery-none" hidden>%s</p>\n' % none
    commands = {}
    for name, title, found in examples(language, nav):
        text += '\n## %s {#%s}\n\n<div class="shots" markdown>\n' % (title, name)
        for session, picture in found:
            text += '[![](img/%s.webp){ loading=lazy } %s](gallery/%s.md)\n' % (picture.name, picture.title, picture.name)
            page = '---\ntitle: %s\nhide: [toc]\nsearch:\n  exclude: true\n---\n\n' % json.dumps(picture.title, ensure_ascii=False)
            page += '[%s](../gallery.md){ .back }\n\n# %s\n\n<div class="example" markdown>\n<div markdown>\n' % ('圖庫' if chinese else 'Gallery', picture.title)
            page += '![%s](../img/%s.webp)\n\n%s\n</div>\n<div markdown>\n' % (picture.title, picture.name, picture.text)
            for file, content in session.files.items():
                page += '```%s title="%s"\n%s```\n\n' % ('grads' if file.endswith('.gs') else 'text', file, content)
            page += '```grads\n%s\n```\n\n' % '\n'.join(session.example(picture))
            commands[picture.name] = '\n'.join(list(session.files.values())+session.example(picture))
            page += ('說明在[%s](../%s.md%s)。資料是[範例檔](../%s)。' if chinese else
                     'Explained in [%s](../%s.md%s). The data are the [sample files](../%s).') % (
                         title, session.page, anchor(picture.heading), 'vvmex-samples.zip' if session.page == 'vvmex' else 'samples.zip')
            pages['gallery/%s.md' % picture.name] = page+'\n</div>\n</div>\n'
        text += '</div>\n'
    text += '\n<script type="application/json" id="gallery-commands">%s</script>\n' % json.dumps(commands).replace('<', '\\u003c')
    pages['gallery.md'] = '---\nsearch:\n  exclude: true\n---\n\n'+text
    return pages


def on_config(config):
    config.extra['homes'] = [language['link'] for language in config.extra['alternate']]
    return config


def on_page_context(context, page, config, nav):
    """The language menu leads to the same page: on_post_page knows how to get there."""
    for number, language in enumerate(config.extra['alternate']):
        language['link'] = '#language-%d' % number
    return context


def on_post_page(output, page, config):
    url = page.url if not page.is_homepage else '' if config.use_directory_urls else 'index.html'
    for number, home in enumerate(config.extra['homes']):
        link = '../'*url.count('/')+(home[2:] if home.startswith('./') else home)+url
        output = output.replace('"#language-%d"' % number, '"%s"' % (link or './'))
    if page.is_homepage and config.theme['language'] == 'en':
        # a browser in Chinese starts with the Chinese half, unless its reader comes from a page of the site
        output = output.replace('</head>', '<script>if(/^zh/i.test(navigator.language)&&!document.referrer.startsWith(location.origin+"/"))'
                                'location.replace("%s")</script></head>' % ('zh/' if config.use_directory_urls else 'zh/index.html'), 1)
    return output


def on_files(files, config):
    chinese = config.theme['language'].startswith('zh')
    for path in sorted((HERE/'img').glob('*.webp')):
        files.append(File.generated(config, 'img/'+path.name, abs_src_path=str(path)))
    for name in 'assets/extra.css', 'assets/gallery.js':
        files.append(File.generated(config, name, abs_src_path=str(HERE/name)))
    files.append(File.generated(config, 'changelog.md', content=release_notes(chinese)))
    for name, archive in zip(('samples.zip', 'vvmex-samples.zip'), samples()):
        files.append(File.generated(config, name, content=archive))
    for name, text in gallery('zh' if chinese else 'en', config.nav).items():
        files.append(File.generated(config, name, content=text))
    return files


def on_nav(nav, config, files):
    """At the foot of a page of the gallery are the pictures before and after it."""
    pages = [file.page for file in files.documentation_pages() if file.src_uri.startswith('gallery/')]
    for one, other in zip(pages, pages[1:]):
        one.next_page, other.previous_page = other, one
    return nav


def table(match):
    """Commands in tables may break after a comma; the cells of wide tables know their heading, for narrow screens."""
    text = re.sub(r'<code>[^<]*</code>', lambda code: code[0].replace(',', ',<wbr>'), match[0])
    heads = [html.escape(re.sub(r'<[^>]*>', '', head), quote=True) for head in re.findall(r'<th[^>]*>(.*?)</th>', text, re.S)]
    if len(heads) < 4:
        return text
    cells = iter(heads*text.count('<tr>'))
    text = re.sub(r'<td', lambda _: '<td data-label="%s"' % next(cells), text)
    return text.replace('<table', '<table data-columns="%d"' % len(heads), 1)


def on_page_content(content, page, config, files):
    if page.file.src_uri == 'changelog.md':          # beside it, the versions only
        for title in page.toc:
            for version in title.children:
                version.children = []
    return re.sub(r'<table>.*?</table>', table, content, flags=re.S)


def on_page_markdown(markdown, page, config, files):
    if page.file.src_uri.startswith('gallery'):
        page.edit_url = None
        return markdown
    language = 'zh' if config.theme['language'].startswith('zh') else 'en'
    page.edit_url = ('%s/edit/main/docs/RELEASE_NOTES.md' % GITHUB if page.file.src_uri == 'changelog.md' else
                     '%s/edit/main/website/%s/%s' % (GITHUB, language, page.file.src_uri))
    return re.sub(r'<!-- (grads|gallery): .*? -->\n+', '', markdown.replace('%VERSION%', VERSION))
