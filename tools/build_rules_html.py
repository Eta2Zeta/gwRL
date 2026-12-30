#!/usr/bin/env python3
"""Build the offline rules reader from source indexes, reviewed annotations and the clarifications register.

Example:
  python3 tools/build_rules_html.py --sources source_index.json national_index.json \
      --annotations game_content/rules/html/annotations.json

Input indexes have sources and sections arrays. An annotation holds the answer to
a register entry's question and the rule sections it belongs to; the title, status,
question and source come from the register. Text is always escaped; source PDFs
remain the authority for figures, merged table cells, and original layout.
The output embeds its styles, script, and text: no server or network is needed.
"""
from __future__ import annotations

import argparse
import base64
import mimetypes
import html
import json
import math
import os
import re
from collections import defaultdict
from pathlib import Path
from urllib.parse import quote

ROOT = Path(__file__).resolve().parents[1]
REGISTER = ROOT / "game_content/rules/clarifications.md"
CATEGORIES = {
    "clarification": ("Developer answered", "i"),
    "fix": ("Fix in v4.4", "✓"),
    "unresolved": ("Open", "?"),
    "players": ("Players answered", "“"),
    "project": ("Adopted", "◇"),
}


def esc(value):
    return html.escape(str(value if value is not None else ""), quote=True)


def clean(value):
    return re.sub(r"\s+", " ", str(value or "")).strip()


def path_from(value):
    path = Path(value)
    return path if path.is_absolute() else ROOT / path


def file_link(value, output, page=None):
    path = path_from(value)
    relative = Path(os.path.relpath(path, output.parent)).as_posix()
    return quote(relative, safe="/.") + (f"#page={page}" if page else "")


def prose_blocks(text):
    """Conservative fallback for text indexes without structured blocks."""
    out = []
    for part in re.split(r"\n\s*\n", text.replace("\f", "\n\n")):
        lines = part.strip().splitlines()
        if not lines:
            continue
        columns = sum(bool(re.search(r"\S\s{3,}\S", line)) for line in lines)
        layout = columns >= max(2, len(lines) // 2)
        out.append({"type": "layout" if layout else "paragraph", "text": "\n".join(lines) if layout else clean(" ".join(lines))})
    return out


def load_indexes(paths):
    sources, sections = {}, []
    for path in paths:
        data = json.loads(path.read_text())
        entries = data.get("sources", [])
        if isinstance(entries, dict):
            entries = [dict(value, id=key) for key, value in entries.items()]
        for entry in entries:
            source = dict(entry)
            source.setdefault("file_path", source.get("source"))
            source.setdefault("id", re.sub(r"[^a-z0-9]+", "-", Path(source["file_path"]).stem.lower()).strip("-"))
            source.setdefault("title", Path(source["file_path"]).stem)
            source.setdefault("pages", source.get("pdf_pages", 0))
            if source["id"] in sources and sources[source["id"]]["file_path"] != source["file_path"]:
                raise ValueError(f"Conflicting source id {source['id']}")
            sources[source["id"]] = source
            # An extraction manifest is usable while a structured index is being
            # prepared. Its fixed-width blocks retain table column relationships.
            if not data.get("sections") and source.get("page_texts"):
                for page, text_file in enumerate(source["page_texts"], 1):
                    text = path_from(text_file).read_text()
                    sections.append({"id": f"{source['id']}-p{page:03}", "title": f"Page {page}",
                                     "source_id": source["id"], "pdf_page": page,
                                     "blocks": prose_blocks(text), "layout_text": text})
        sections.extend(data.get("sections", []))
    seen = set()
    for section in sections:
        if section["id"] in seen:
            raise ValueError(f"Duplicate section id {section['id']}")
        seen.add(section["id"])
        if section["source_id"] not in sources:
            raise ValueError(f"Unknown source for section {section['id']}")
        section.setdefault("blocks", prose_blocks(section.get("text", "")))
    if not sources or not sections:
        raise ValueError("The source indexes contain no readable rules")
    return sources, sections


def register_entries():
    """The title, status, question and source of each entry of the register, by its ID, and the register's date."""
    text = REGISTER.read_text(encoding="utf-8").replace("'", "’")
    titles = dict(re.findall(r"^## (RCL-\d{3}): (.+)$", text, re.MULTILINE))
    rows = re.findall(r"^\| \[(RCL-\d{3})\]\((#[^)]+)\) \| ([^|]+) \| ([^|]+) \| [^|]+ \| ([^|]+) \|$", text, re.MULTILINE)
    categories = {label: key for key, (label, _) in CATEGORIES.items()}
    entries = {issue: {"title": titles[issue], "anchor": anchor, "category": categories[status], "question": question,
                       "source": source.replace("GWE", "Global War ’36 Enthusiast")}
               for issue, anchor, status, question, source in rows}
    return entries, re.search(r"^Updated: (.+)\.$", text, re.MULTILINE)[1]


def map_views(views, board, places, nodes):
    """Draw only the relevant outlines. Load the local board on demand."""
    if not views:
        return ""
    panels = []
    for label, zones in views.items():
        rings = [ring for z in zones for ring in board["zones"][z]]
        xs = [x for ring in rings for x in ring[::2]]
        ys = [y for ring in rings for y in ring[1::2]]
        width, height = max(xs) - min(xs), max(ys) - min(ys)
        pad = max(32, round(.08 * max(width, height)))
        w, h = max(width, height) + pad * 2, max(height, round(.46 * width)) + pad * 2
        left = min(max(0, (max(xs) + min(xs) - w) // 2), board["width"] - w)
        top = min(max(0, (max(ys) + min(ys) - h) // 2), board["height"] - h)
        lines, markers, labels = [], [], []
        points = [places[z] for z in zones]
        margin = min(min(x - left, left + w - x, y - top, top + h - y) for x, y in points)
        spacing = min((math.dist(p, q) for i, p in enumerate(points) for q in points[:i]), default=w)
        radius = min(max(6, round(w * .028)), int(margin * .9), int(spacing * .42))
        if radius * 320 / max(w, h) < 5:
            raise ValueError(f"{label} needs a closer map view for readable markers")
        for i, zone in enumerate(zones, 1):
            x, y = places[zone]
            path = "".join("M" + " ".join(map(str, p)) + "Z" for p in board["zones"][zone])
            lines.append(f'<path class="{esc(nodes[zone]["type"])}" d="{path}"/>')
            markers.append(f'<g transform="translate({x} {y})"><circle r="{radius}"/>'
                           f'<text y="{radius * .37:.1f}" font-size="{radius * 1.2:.1f}">{i}</text></g>')
            labels.append(f'<span><b>{i}</b>{esc(nodes[zone]["name"])}</span>')
        panels.append(f'''<div class="question-map" hidden>
          <svg viewBox="{left} {top} {w} {h}" role="img" aria-label="{esc(label)}">
            <g class="traces">{"".join(lines)}{"".join(markers)}</g></svg>
          <div class="map-key">{"".join(labels)}</div></div>''')
    options = ''.join(f'<option>{esc(key)}</option>' for key in views)
    select = f'<select aria-label="Map area">{options}</select>' if len(views) > 1 else ""
    return f'''<details class="map-example"><summary>Show on map</summary>
        <div class="view-controls">{select}<label><input type="checkbox" checked disabled>Tile outlines</label></div>
        {"".join(panels)}<span class="map-status" role="status"></span></details>'''


def developer_questions(entries, notes, output):
    """Keep the unsent drafts distinct from questions already discussed."""
    questions = (ROOT / "docs/questions.md").read_text().split("## Questions for the developers\n", 1)[1].split("\n## ", 1)[0]
    rows = re.findall(r"^- \[(Q-\d+) / (RCL-\d+)\]\([^)]+\) — (.+)$", questions, re.MULTILINE)
    queue = [(q, k) for q, k, _ in rows]
    pending = {k for k, v in entries.items() if "Not yet sent." in v["source"]}
    if len(queue) != len(pending) or {k for _, k in queue} != pending or len({q for q, _ in queue}) != len(queue):
        raise ValueError("The developer list must name each unsent question once")
    followups = re.findall(r"^- \[(Q-\d+) · (RCL-\d+)\]\([^)]+\) — ([^\n]+)\n\n((?:  .+\n)+)", questions, re.MULTILINE)
    later = {q: (issue, title, text) for q, issue, title, text in followups}
    if len(later) != len(re.findall(r"^- \[Q-\d+ · RCL-", questions, re.MULTILINE)) or later.keys() & {q for q, _ in queue}:
        raise ValueError("A developer follow-up is missing its example or has a repeated number")
    bodies = dict(re.findall(r"^## (RCL-\d+): (.*?)(?=^## |\Z)", REGISTER.read_text(), re.MULTILINE | re.DOTALL))
    scenario = ROOT / "game_content/scenarios/world_1936"
    settings = json.loads((scenario / "rulings.json").read_text())
    places = json.loads((scenario / "positions.json").read_text())["positions"]
    maps = ROOT / "game_content/maps"
    board = json.loads((maps / "gw36_outlines.json").read_text())
    nodes = json.loads((maps / "gw36_manual_map.json").read_text())["nodes"]
    notes = {n["id"]: n for n in notes}

    def discussions(category):
        return [(k, k) for k, v in entries.items() if k not in pending and v["category"] == category]

    confirmations = [(k, k) for k, note in notes.items() if "confirmation" in note]
    linked = re.findall(r"\(\.\./game_content/rules/html/index\.html#(RCL-\d+)\)", questions)
    if sorted(linked) != sorted(k for k, _ in discussions("project") + confirmations):
        raise ValueError("Link each project ruling and confirmation once from the developer list")
    cards, groups, seen = [], [], set()
    for status, rows in [("Unsent", queue), ("Unsent follow-ups", [(q, f[0]) for q, f in later.items()]),
                         ("Project answer only", discussions("project")), ("Confirm an earlier answer", confirmations),
                         ("Discussed · Open", discussions("unresolved")),
                         ("Players answered", discussions("players"))]:
        options = []
        for qid, issue in rows:
            if qid in seen:
                raise ValueError(f"{qid} appears in more than one question group")
            seen.add(qid)
            entry = entries[issue]
            note = notes[issue]
            body = bodies[issue]
            title = entry["title"]
            entry.setdefault("drafts", []).append(qid)
            if qid in later:
                _, title, draft = later[qid]
            elif issue in pending:
                match = re.search(r"\*\*Question:\*\* (.*?)\n\n\*\*Sources:\*\*", body, re.DOTALL)
                if entry["category"] != "unresolved" or not match:
                    raise ValueError(f"{issue} needs an open question followed by its sources")
                draft = match[1]
            elif "confirmation" in note:
                title, draft = note["confirmation"]["title"], note["confirmation"]["draft"]
            else:
                draft = note.get("draft", "")
            if re.search(r"\b(?:Q|RCL)-\d+|\]\(|https?://", draft) or "?" not in draft or not re.search(r"\bpp?\d", draft):
                raise ValueError(f"{qid} needs a self-contained question and a page reference")
            paragraphs = "".join(f"<p>{esc(clean(p))}</p>" for p in draft.split("\n\n"))
            reference = qid if qid in later else issue
            defaults = "".join(f'<li>{esc(r["label"])} · <b>{esc(r["options"][r["default"]])}</b></li>'
                               for r in settings.values() if r["source"] == reference or r.get("follow_up") == reference)
            answer = ""
            if qid in later:
                answer = f'<p class="player-answer"><b>Earlier discussion</b> · {esc(note["body"])}</p>'
            elif "confirmation" in note:
                answer = f'<p class="player-answer"><b>Earlier answer</b> · {esc(note["body"])}</p><p>{esc(note["confirmation"]["scope"])}</p>'
            if defaults:
                answer += f'<div class="table-answer"><strong>World table default</strong><ul>{defaults}</ul></div>'
            elif qid in later or entry["category"] == "unresolved":
                raise ValueError(f"{issue} has no world table setting")
            if qid not in later and entry["category"] == "players":
                answer = f'<p class="player-answer"><b>Player interpretation</b> · {esc(note["body"])}</p>' + answer
            if entry["category"] == "project":
                answer = f'<p class="player-answer"><b>Project ruling</b> · {esc(note["body"])}</p>'
            options.append(f'<option value="{qid}">{qid} · {esc(title)}</option>')
            link = f'#note-{issue}-{esc(note["section_ids"][0])}'
            views = map_views(note.get("map_views"), board, places, nodes)
            cards.append(f'''<article id="{qid}" class="question-card" data-issue="{issue}" hidden>
              <h3>{esc(title)}</h3>
              <div class="draft">{paragraphs}</div>{views}{answer}
              <a href="{link}">Read {issue} beside the rule</a></article>''')
        if options:
            groups.append(f'<optgroup label="{status}">{"".join(options)}</optgroup>')
    if not cards:
        return ""
    return f'''<details id="developer-questions" data-board="{file_link(board["source"], output)}"
      data-width="{board["width"]}" data-height="{board["height"]}">
      <summary>Questions for the developers <span>{len(queue) + len(later)} unsent · {len(cards)} total</span></summary>
      <input id="question-search" type="search" placeholder="Find a topic, place or number" aria-label="Find a developer question">
      <div class="question-picker"><select aria-label="Choose a question">{"".join(groups)}</select>
        <button type="button" class="quiet-button" id="previous-question">Previous</button>
        <button type="button" class="quiet-button" id="next-question">Next</button></div>
      <div id="draft-number" role="status"></div>{"".join(cards)}
      <button type="button" class="quiet-button" id="copy-question">Copy question</button>
      <span role="status" id="copy-status"></span></details>'''


def annotation_html(note, entry, instance, output):
    category = entry["category"]
    label, icon = CATEGORIES[category]
    outside = 'target="_blank" rel="noopener noreferrer"'
    title, source = (text[0].upper() + text[1:] for text in (entry["title"], entry["source"]))
    source = re.sub(r"\[([^\]]+)\]\((https://[^)]+)\)", rf'<a href="\2" {outside}>\1 <span aria-hidden="true">↗</span></a>', esc(source))
    paragraphs = "".join(f"<p>{esc(p)}</p>" for p in note["body"].split("\n\n"))
    for qid in entry.get("drafts", []):
        source += f' <a href="#{qid}">Read {qid}</a>'
    return f'''<aside class="annotation {category}" id="note-{esc(note['id'])}-{instance}" data-category="{category}" data-note-id="{esc(note['id'])}" aria-label="{label}: {esc(note['id'])}">
      <div class="annotation-kicker"><span class="note-symbol" aria-hidden="true">{icon}</span>{label}<span class="annotation-id">{esc(note["id"])}</span></div>
      <h3>{esc(title)}</h3><p class="annotation-question">{esc(entry["question"])}</p>{paragraphs}
      <footer><span>{source}</span><a href="{file_link(REGISTER, output)}{esc(entry["anchor"])}" {outside}>Register entry <span aria-hidden="true">↗</span></a></footer></aside>'''


def block_html(block, source, output):
    kind = block.get("type", "paragraph")
    anchor = f' id="{esc(block["id"])}"' if block.get("id") else ""
    text = block.get("text", "")
    if kind == "table":
        rows = block.get("rows", [])
        rendered = []
        for i, row in enumerate(rows):
            tag = "th" if i == 0 and block.get("header", True) else "td"
            scope = ' scope="col"' if tag == "th" else ""
            cells = "".join(f'<{tag}{scope}>{esc(cell)}</{tag}>' for cell in row)
            rendered.append(f"<tr>{cells}</tr>")
        caption = f'<caption>{esc(block["caption"])}</caption>' if block.get("caption") else ""
        return f'<div class="table-wrap"{anchor}><table>{caption}<tbody>{"".join(rendered)}</tbody></table><div class="table-source">Table transcription · <a href="{file_link(source["file_path"], output, block.get("pdf_page"))}">Check original layout ↗</a></div></div>'
    if kind in ("heading", "subheading"):
        return f'<h3 class="rule-heading"{anchor}>{esc(text)}</h3>'
    if kind in ("layout", "pre", "source_layout"):
        return f'<div class="layout-block"{anchor}><span class="layout-label">Source layout</span><pre>{esc(text)}</pre></div>'
    if kind == "list":
        items = block.get("items", [text])
        tag = "ol" if block.get("ordered") else "ul"
        return f'<{tag} class="rule-list"{anchor}>' + "".join(f"<li>{esc(item)}</li>" for item in items) + f'</{tag}>'
    if kind == "image":
        data_url = block.get("data_url")
        if data_url:
            header, encoded = data_url.split(",", 1)
            image_type = re.fullmatch(r"data:(image/[a-zA-Z0-9.+-]+);base64", header)
            if not image_type:
                raise ValueError(f"Invalid embedded image type for {block.get('id', 'source image')}")
            mime = image_type[1]
            image_bytes = base64.b64decode(encoded, validate=True)
        else:
            value = block.get("file_path", block.get("path"))
            if not value:
                return ""
            path = path_from(value)
            mime = mimetypes.guess_type(path.name)[0] or "image/png"
            image_bytes = path.read_bytes()
        encoded = base64.b64encode(image_bytes).decode("ascii")
        dimensions = ""
        if image_bytes.startswith(b"\x89PNG\r\n\x1a\n"):
            width = int.from_bytes(image_bytes[16:20], "big")
            height = int.from_bytes(image_bytes[20:24], "big")
            dimensions = f' width="{width}" height="{height}"'
        caption = block.get("caption", block.get("text", ""))
        return f'<figure{anchor}><img loading="lazy"{dimensions} src="data:{mime};base64,{encoded}" alt="{esc(block.get("alt", caption or "Source rule figure"))}"><figcaption>{esc(caption)}</figcaption></figure>'
    return f'<p class="rule-paragraph"{anchor}>{esc(text)}</p>'


def render(sources, sections, annotation_data, output):
    review = annotation_data["review"]
    notes = annotation_data["annotations"]
    entries, updated = register_entries()
    without_entry = sorted({note["id"] for note in notes} ^ set(entries))
    if without_entry:
        raise ValueError("Every register entry needs one note and every note an entry: " + ", ".join(without_entry))
    questions = developer_questions(entries, notes, output)
    known_sections = {s["id"] for s in sections}
    by_section = defaultdict(list)
    unplaced = []
    for note in notes:
        targets = note.get("section_ids", [note["section_id"]] if note.get("section_id") else [])
        if not targets and note.get("anchor", {}).get("section_id"):
            targets = [note["anchor"]["section_id"]]
        valid = [target for target in targets if target in known_sections]
        for target in valid:
            by_section[target].append(note)
        if not valid or any(target not in known_sections for target in targets):
            unplaced.append(note)
    grouped = defaultdict(list)
    for section in sections:
        grouped[section["source_id"]].append(section)
    toc, articles, source_options = [], [], []
    counts = {key: sum(entry["category"] == key for entry in entries.values()) for key in CATEGORIES}
    for source_id, source in sources.items():
        source_options.append(f'<option value="{esc(source_id)}">{esc(source["title"])}</option>')
        links = []
        for section in grouped[source_id]:
            number = section.get("number") or ""
            title = section.get("title", "Untitled section")
            label = f"{number} {title}".strip()
            links.append(f'<a href="#{esc(section["id"])}" data-source="{esc(source_id)}"><span>{esc(number)}</span>{esc(title)}' + (f'<b aria-label="{len(by_section[section["id"]])} annotations">{len(by_section[section["id"]])}</b>' if by_section[section["id"]] else "") + '</a>')
            remaining = list(by_section[section["id"]])
            body = []
            if section == grouped[source_id][0] and source.get("historical_scope_note"):
                body.append(f'<p class="edition-caveat">Edition note: {esc(source["historical_scope_note"])}</p>')
            for block in section["blocks"]:
                body.append(block_html(block, source, output))
                matched = []
                for note in remaining:
                    block_ids = note.get("block_ids", [])
                    quotation = note.get("quote", note.get("anchor", {}).get("quote", ""))
                    if (block.get("id") and block["id"] in block_ids) or (quotation and clean(quotation).casefold() in clean(block.get("text", "")).casefold()):
                        matched.append(note)
                        body.append(annotation_html(note, entries[note["id"]], esc(section["id"]), output))
                remaining = [n for n in remaining if n not in matched]
            if remaining:
                body.append('<div class="related-notes"><span class="related-label">Discussion attached to this rule</span>')
                body.extend(annotation_html(note, entries[note["id"]], esc(section["id"]), output) for note in remaining)
                body.append('</div>')
            layout = section.get("layout_text", section.get("raw_layout", ""))
            if isinstance(layout, dict):
                layout = "\n\n".join(f"Page {page}\n{text}" for page, text in layout.items())
            if layout:
                body.append(f'<details class="original-layout"><summary>Text in original page layout</summary><pre>{esc(layout)}</pre></details>')
            page = section.get("pdf_page")
            end_page = section.get("pdf_page_end", page)
            page_label = f"PDF p. {page}" + (f"–{end_page}" if end_page and end_page != page else "") if page else "Original PDF"
            source_link = file_link(source["file_path"], output, page)
            articles.append(f'''<article class="rule-section" id="{esc(section['id'])}" data-source="{esc(source_id)}" data-note-count="{len(by_section[section['id']])}">
              <header class="section-header"><div class="section-meta">{esc(source['title'])} <span>·</span> <a href="{source_link}">{page_label} ↗</a></div>
              <h2><span class="rule-number">{esc(number)}</span>{esc(title)}<a class="permalink" href="#{esc(section['id'])}" aria-label="Link to {esc(label)}">#</a></h2></header>
              <div class="rule-body">{''.join(body)}</div></article>''')
        toc.append(f'<details class="toc-document"{" open" if source_id == next(iter(sources)) else ""}><summary>{esc(source["title"])}<small>{len(links)} sections</small></summary><nav aria-label="{esc(source["title"])}">{"".join(links)}</nav></details>')
    if unplaced:
        articles.append('<article class="rule-section unplaced" id="unplaced-discussions" data-source="" data-note-count="' + str(len(unplaced)) + '"><header class="section-header"><h2>Discussions awaiting a rule anchor</h2><p>These reviewed messages are retained here until their source section is identified.</p></header>' + ''.join(annotation_html(n, entries[n["id"]], 'unplaced', output) for n in unplaced) + '</article>')
    sources_summary = "".join(f'<li><div><a href="{file_link(s["file_path"], output)}">{esc(s["title"])}</a>' + (f'<small class="source-caveat">{esc(s["historical_scope_note"])}</small>' if s.get("historical_scope_note") else "") + f'<span>{esc(s.get("version", ""))} · {esc(s.get("pages", ""))} PDF pages</span></div></li>' for s in sources.values())
    context = {
        "QUESTIONS": questions,
        "CSS": (ROOT / "tools/rules_reader.css").read_text(), "JS": (ROOT / "tools/rules_reader.js").read_text(),
        "TOC": "".join(toc), "ARTICLES": "".join(articles), "OPTIONS": "".join(source_options),
        "COVERAGE": esc(review["coverage_note"]), "WINDOW": esc(review["date_label"]), "SOURCE_COUNT": str(len(sources)),
        "SECTION_COUNT": str(len(sections)), "NOTE_COUNT": str(len(notes)), "SOURCES": sources_summary,
        "CLARIFICATIONS": str(counts["clarification"]), "FIXES": str(counts["fix"]), "UNRESOLVED": str(counts["unresolved"]),
        "PLAYERS": str(counts["players"]),
        "PROJECT_LEGEND": '<span class="legend-item project"><b>◇</b>Adopted <small>Settled by the user for this project</small></span>' if counts["project"] else "",
        "PROJECT_FILTER": f'<button class="category-filter project" data-category="project" aria-pressed="true">Adopted <span>{counts["project"]}</span></button>' if counts["project"] else "",
        "UPDATED": esc(updated), "UNPLACED": str(len(unplaced)),
    }
    template = (ROOT / "tools/rules_reader_template.html").read_text()
    for key, value in context.items():
        template = template.replace("{{" + key + "}}", value)
    return template, unplaced


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sources", type=Path, nargs="+", required=True)
    parser.add_argument("--annotations", type=Path, default=ROOT / "game_content/rules/html/annotations.json")
    parser.add_argument("--output", type=Path, default=ROOT / "game_content/rules/html/index.html")
    parser.add_argument("--strict", action="store_true", help="Fail if any annotation cannot be placed")
    args = parser.parse_args()
    sources, sections = load_indexes(args.sources)
    annotations = json.loads(args.annotations.read_text())
    output = args.output.resolve()
    text, unplaced = render(sources, sections, annotations, output)
    if unplaced and args.strict:
        raise SystemExit("Unmatched annotations: " + ", ".join(n["id"] for n in unplaced))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(text)
    print(f"Built {output}: {len(sources)} sources, {len(sections)} sections, {len(annotations['annotations'])} annotations, {len(unplaced)} awaiting anchors")


if __name__ == "__main__":
    main()
