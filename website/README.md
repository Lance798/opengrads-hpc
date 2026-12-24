# The documentation website

https://lance798.github.io/opengrads-hpc/ is made from this folder with
[Material for MkDocs](https://squidfunk.github.io/mkdocs-material/).

| | |
|---|---|
| `en/`, `zh/` | The pages, in English and Traditional Chinese, with the same names |
| `img/` | The pictures, for both languages; `check.py` draws them |
| `mkdocs.yml`, `mkdocs.zh.yml` | The menu and settings; the second has only what differs |
| `hooks.py` | Adds the pictures, the release notes (from `docs/RELEASE_NOTES.md`), and `samples.zip`; colors GrADS code |
| `samples/make.py` | Makes the sample data that the examples use |
| `check.py` | Runs the commands on the pages, and draws the pictures |

## Change a page

Edit it in `en/` and `zh/`. The commands have to be the same in both. In Chinese,
write a paragraph on one line; a line end would show as a blank.

```bash
python3 -m venv ~/website && . ~/website/bin/activate
pip install -r website/requirements.txt Pillow
mkdocs serve -f website/mkdocs.yml               # shows it at http://127.0.0.1:8000/opengrads-hpc/
python3 website/check.py vectors                 # runs the commands of vectors.md with ./opengrads
python3 website/check.py --pictures vectors      # and draws its pictures again
```

`python3 website/check.py --help` tells how a page says which commands belong to a
picture, and which are not run. `%VERSION%` in a page is the number in
`release/VERSION`, and

```html
<span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span>
```

marks what OpenGrADS does not have.

## Publish it

The workflow [website.yml](../.github/workflows/website.yml) builds both languages
for every pull request that touches them, and publishes them when it is merged into
`main`. The repository needs *Settings > Pages > Source: GitHub Actions*, once.
CI also runs all commands on the pages with the new archive.
