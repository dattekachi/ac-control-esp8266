"""Build and gzip-compress web assets from web_src/ into data/index.html.gz.

Runs automatically as a PlatformIO pre-script or standalone via:
    python scripts/build_web.py [--force]
"""

import gzip
import re
import sys
from pathlib import Path


def minify_css(css: str) -> str:
    """Minify CSS while preserving media queries and functional expressions."""
    css = re.sub(r"/\*.*?\*/", "", css, flags=re.DOTALL)
    css = re.sub(r"\s+", " ", css)
    css = re.sub(r"\s*([{};,])\s*", r"\1", css)
    css = re.sub(r":\s+", ":", css)
    css = css.replace(";}", "}")
    return css.strip()


def minify_js(js: str) -> str:
    """Strip JS comments safely without corrupting string or template literals."""
    out: list[str] = []
    i = 0
    n = len(js)
    state = "normal"  # normal, single, double, template

    while i < n:
        ch = js[i]
        nxt = js[i + 1] if i + 1 < n else ""

        if state == "normal":
            if ch == "'":
                state = "single"
                out.append(ch)
            elif ch == '"':
                state = "double"
                out.append(ch)
            elif ch == "`":
                state = "template"
                out.append(ch)
            elif ch == "/" and nxt == "/":
                i += 2
                while i < n and js[i] != "\n":
                    i += 1
                continue
            elif ch == "/" and nxt == "*":
                i += 2
                while i + 1 < n and not (js[i] == "*" and js[i + 1] == "/"):
                    i += 1
                i += 2
                out.append(" ")
                continue
            else:
                out.append(ch)
        else:
            out.append(ch)
            if ch == "\\" and i + 1 < n:
                i += 1
                out.append(js[i])
            elif state == "single" and ch == "'":
                state = "normal"
            elif state == "double" and ch == '"':
                state = "normal"
            elif state == "template" and ch == "`":
                state = "normal"

        i += 1

    cleaned_lines = [line.strip() for line in "".join(out).splitlines()]
    return "\n".join(line for line in cleaned_lines if line)


def minify_html(html: str) -> str:
    """Remove HTML comments and redundant blank lines."""
    html = re.sub(r"<!--.*?-->", "", html, flags=re.DOTALL)
    lines = [line.strip() for line in html.splitlines()]
    return "\n".join(line for line in lines if line)


def build_web(project_dir: Path, force: bool = False) -> None:
    """Inline CSS/JS into index.html, minify, and write data/index.html.gz."""
    web_src = project_dir / "web_src"
    html_path = web_src / "index.html"
    css_path = web_src / "style.css"
    js_path = web_src / "script.js"
    data_dir = project_dir / "data"
    out_path = data_dir / "index.html.gz"
    # PlatformIO SCons executes extra_scripts via exec() without __file__ in globals.
    script_path = Path(__file__).resolve() if "__file__" in globals() else (project_dir / "scripts" / "build_web.py")

    sources = [html_path, css_path, js_path, script_path]
    for src in sources:
        if not src.exists():
            raise FileNotFoundError(f"Missing web source file: {src}")

    if not force and out_path.exists():
        latest_src_mtime = max(src.stat().st_mtime for src in sources)
        if out_path.stat().st_mtime >= latest_src_mtime:
            print(f"[build_web] Up to date: {out_path}")
            return

    html = minify_html(html_path.read_text(encoding="utf-8"))
    css = minify_css(css_path.read_text(encoding="utf-8"))
    js = minify_js(js_path.read_text(encoding="utf-8"))

    css_pattern = re.compile(r'<link\s+rel=["\']stylesheet["\']\s+href=["\']style\.css["\']\s*/?>')
    js_pattern = re.compile(r'<script\s+src=["\']script\.js["\']\s*>\s*</script>')

    if not css_pattern.search(html):
        raise RuntimeError('Could not find <link rel="stylesheet" href="style.css"> in web_src/index.html')
    if not js_pattern.search(html):
        raise RuntimeError('Could not find <script src="script.js"></script> in web_src/index.html')

    # Use lambda replacements so backslashes inside minified CSS/JS are not interpreted as regex escapes.
    bundled = css_pattern.sub(lambda _: f"<style>{css}</style>", html, count=1)
    bundled = js_pattern.sub(lambda _: f"<script>{js}</script>", bundled, count=1)

    raw_bytes = bundled.encode("utf-8")
    data_dir.mkdir(parents=True, exist_ok=True)
    with open(out_path, "wb") as raw_file:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw_file, compresslevel=9, mtime=0) as gz:
            gz.write(raw_bytes)

    gz_size = out_path.stat().st_size
    ratio = (1.0 - (gz_size / len(raw_bytes))) * 100.0
    print(f"[build_web] Built {out_path.relative_to(project_dir)}: {len(raw_bytes)} B -> {gz_size} B ({ratio:.1f}% saved)")


def _run_from_platformio() -> None:
    try:
        Import("env")  # type: ignore[name-defined]  # noqa: F821
    except NameError:
        return
    project_dir = Path(env["PROJECT_DIR"])  # type: ignore[name-defined]  # noqa: F821
    build_web(project_dir)


if __name__ == "__main__":
    force_flag = "--force" in sys.argv[1:]
    root_dir = Path(__file__).resolve().parent.parent
    build_web(root_dir, force=force_flag)
else:
    _run_from_platformio()
