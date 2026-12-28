"""Render the subset of Markdown used by the bundled, trusted arena manuals."""
from html import escape
from pathlib import Path
import posixpath
import re
import sys

ROOT=Path(__file__).resolve().parents[1]
TARGET=ROOT/"arena/start.html"
TOC=[]
serial=0


def inline(s,prefix):
    text=escape(s)
    def link(m):
        image,title,ref=m.groups()
        if not ref.startswith("https://"):
            ref=posixpath.normpath(prefix+ref)
        return f'<img alt="{title}" src="{ref}" loading="lazy">' if image else f'<a href="{ref}">{title}</a>'
    text=re.sub(r"(!?)\[([^\]]+)\]\(([^)]+)\)",link,text)
    text=re.sub(r"\*\*(.+?)\*\*",r"<strong>\1</strong>",text)
    text=re.sub("\x60([^\x60]+)\x60",r"<code>\1</code>",text)
    return text


def markdown(rel,tag):
    global serial
    file=ROOT/rel
    prefix="../docs/" if file.parent.name=="docs" else "./"
    lines=file.read_text("utf-8").splitlines()
    result=[f'<article id="{tag}">']
    i=0
    while i<len(lines):
        raw=lines[i].strip()
        i+=1
        if not raw:
            continue
        if raw.startswith("#"):
            level=len(raw.split(" ")[0])
            name=raw[level+1:]
            anchor=tag if level==1 else f"{tag}-{serial}"
            serial+=1
            if level<=2:
                TOC.append((level,name,anchor))
            if level==1:
                result.append(f'<h2>{escape(name)}</h2>')
            else:
                result.append(f'<h{level+1} id="{anchor}">{inline(name,prefix)}</h{level+1}>')
                if name=="MCP 连接":
                    result.append('<div class="config"><h4>本机配置</h4><div class="switch"><button id="jsonConfig" aria-pressed="true">JSON</button><button id="tomlConfig" aria-pressed="false">Codex TOML</button></div><pre><code id="config"></code></pre></div>')
            continue
        if raw.startswith("\x60"*3):
            code=[]
            while i<len(lines) and not lines[i].startswith("\x60"*3):
                code.append(lines[i])
                i+=1
            assert i<len(lines)
            i+=1
            result.append("<pre><code>"+escape("\n".join(code))+"</code></pre>")
            continue
        if raw.startswith("|"):
            rows=[raw]
            while i<len(lines) and lines[i].startswith("|"):
                rows.append(lines[i])
                i+=1
            assert len(rows)>2 and "---" in rows[1]
            result.append('<div class="sheet"><table>')
            for n,row in enumerate(rows):
                if n==1:
                    continue
                t="th" if n==0 else "td"
                result.append("<tr>"+''.join(f'<{t}>{inline(v.strip(),prefix)}</{t}>' for v in row[1:-1].split("|"))+"</tr>")
            result.append("</table></div>")
            continue
        if re.match(r"^(-|[0-9]+\.) ",raw):
            t="ul" if raw.startswith("-") else "ol"
            items=[raw]
            while i<len(lines) and re.match(r"^(-|[0-9]+\.) ",lines[i]):
                items.append(lines[i])
                i+=1
            result.append(f"<{t}>"+''.join("<li>"+inline(s.split(" ",1)[1],prefix)+"</li>" for s in items)+f"</{t}>")
            continue
        result.append("<p>"+inline(raw,prefix)+"</p>")
    return "\n".join(result+["</article>"])


def generate():
    chapters=[markdown("docs/AI竞技场.md","play"),markdown("arena/PROMPT.md","prompt"),
              markdown("arena/BOT_API.md","api"),markdown("arena/REPLAY.md","replay")]
    nav="".join(f'<a class="level{level}" href="#{anchor}">{escape(title)}</a>' for level,title,anchor in TOC)
    page=(ROOT/"tools/arena_guide.html.in").read_text("utf-8")
    return page.replace("<!--NAV-->",nav).replace("<!--GUIDE-->","\n".join(chapters)).replace(
        "<!--PROMPT-->",escape((ROOT/"arena/PROMPT.md").read_text("utf-8")))


if __name__=="__main__":
    content=generate()
    if "--check" in sys.argv:
        if not TARGET.exists() or TARGET.read_text("utf-8")!=content:
            sys.exit("Run python tools/arena_guide.py to update the arena manual")
    else:
        TARGET.write_text(content,encoding="utf-8",newline="\n")
