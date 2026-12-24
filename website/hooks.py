"""What mkdocs.yml and mkdocs.zh.yml share: pictures, sample data, the release notes, and colors for GrADS code."""
import html
import io
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile

from mkdocs.structure.files import File
from pygments import lexers
from pygments.lexer import RegexLexer, bygroups
from pygments.token import Comment, Keyword, Name, Number, Operator, String, Text

HERE = Path(__file__).resolve().parent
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
    """The data that the examples use, as samples.zip."""
    with tempfile.TemporaryDirectory() as folder:
        subprocess.run([sys.executable, str(HERE/'samples/make.py'), folder], check=True)
        data = io.BytesIO()
        with zipfile.ZipFile(data, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for path in sorted(Path(folder).iterdir()):
                archive.write(path, 'opengrads-samples/'+path.name)
        return data.getvalue()


def release_notes(chinese):
    """docs/RELEASE_NOTES.md as a page: links into docs/ go to GitHub."""
    text = (ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8')
    text = re.sub(r'\n<!--.*?-->\n', '\n', text)
    text = re.sub(r'\]\((?!https?:|#)([^)\s]+)\)', r'](%s/blob/v%s/docs/\1)' % (GITHUB, VERSION), text).replace('/docs/../', '/')
    text = re.sub(r'(?m)^## opengrads-hpc (\S+)$', r'## \1', text)
    head = ('# 版本說明\n\n每一版更新了什麼，新的在最前面（英文）。下載在 [GitHub releases](%s/releases)。\n\n' if chinese else
            '# Release notes\n\nWhat each version brought, the newest first. Downloads are under [GitHub releases](%s/releases).\n\n')
    return '---\nsearch:\n  boost: 0.1\n---\n\n'+head % GITHUB+text        # the other pages explain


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
    files.append(File.generated(config, 'assets/extra.css', abs_src_path=str(HERE/'assets/extra.css')))
    files.append(File.generated(config, 'changelog.md', content=release_notes(chinese)))
    files.append(File.generated(config, 'samples.zip', content=samples()))
    return files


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
    language = 'zh' if config.theme['language'].startswith('zh') else 'en'
    page.edit_url = ('%s/edit/main/docs/RELEASE_NOTES.md' % GITHUB if page.file.src_uri == 'changelog.md' else
                     '%s/edit/main/website/%s/%s' % (GITHUB, language, page.file.src_uri))
    return re.sub(r'<!-- grads: .*? -->\n+', '', markdown.replace('%VERSION%', VERSION))
