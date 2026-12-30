# Annotated rules reader

Open [index.html](index.html) directly in a browser. It holds the main v4.3
rulebook, all 13 local national sheets and, beside the rules they concern, the
entries of the [clarification register](../clarifications.md) as colored notes.
Text, styles, scripts and three image-only setup pages are embedded in the
generated HTML. Original PDFs and Discord messages are links; neither is loaded
to display the reader. The banner says which discussion has been read, and
edition caveats stand beside the affected sources.

Open [Questions for the developers](index.html#developer-questions) to review
one case at a time. Search by topic, place or number. New cases and
[follow-ups](index.html#Q-071) come first.
The picker also lists [project rulings awaiting confirmation](index.html#RCL-009),
[parts of an earlier answer to confirm](index.html#RCL-019),
[questions already raised](index.html#RCL-049) and [answers from players](index.html#RCL-080).
**Copy question** leaves out defaults and opinions. Nothing is sent.

Choose **Show on map** to see the places in a question. **Tile outlines**
lets you compare the trace with the printed board. Without the local board
image, the outlines and key still work. The optional `map_views` in a note
names each view and its [tile IDs](../../maps/gw36_outlines.json).

The reader takes the [unsent list](../../../docs/questions.md#questions-for-the-developers)
and follow-up examples from the questions page. A new register entry’s
draft runs from **Question** to **Sources**. Older discussions use the
annotation’s `draft`. When a developer answered only part, `confirmation`
separates the remaining question from the answer.
The defaults come from the
[world scenario](../../scenarios/world_1936/rulings.json). Rebuild it after
changing any of these or an annotation.

```sh
python3 tools/build_rules_html.py \
  --sources game_content/rules/html/source_index.json \
  --annotations game_content/rules/html/annotations.json \
  --strict
```

`tests/test_documentation.py` checks that the reader is current.

`source_index.json` retains extracted paragraphs, headings, tables and page
references. National-sheet column layouts remain searchable fixed-width text;
three image-only setup pages are explicitly identified and retain their PNG bytes
as base64 data URLs. Regeneration uses those embedded bytes, so a fresh checkout
does not need the optional local PNG files. Their paths remain as provenance;
the repository's image-ignore policy is unchanged. Table transcriptions keep
blank merged cells and link to the original PDF layout. The original documents
remain authoritative for figures and exact layout.

`annotations.json` holds one note for each register entry: the answer in short
and the rule sections it stands beside.

```json
{
  "schema_version": 2,
  "review": {
    "date_label": "26 August 2025–27 December 2026",
    "coverage_note": "Describe exactly what was reviewed and any gaps."
  },
  "annotations": [
    {
      "id": "RCL-013",
      "body": "The answer to the entry's question.",
      "section_ids": ["rb-10-6-2"],
      "quote": "Optional exact rule phrase for paragraph placement",
      "block_ids": []
    }
  ]
}
```

A note's title, status, question and source, with its links to the Discord
messages, come from the register's headings and
[index](../clarifications.md#issue-index), so they are changed there. The status
gives the color: Developer answered blue, Fix in v4.4 green, Open amber, Players
answered purple, Adopted gray. A note can stand beside several rules; the reader
reports both placements and unique notes.

`--strict` rejects unmatched section anchors. An annotation
with a matching block ID or rule quote appears immediately after that block;
otherwise it appears at the end of the referenced rule. HTML in source text or
annotation bodies is escaped.

Reader assets are maintained in `tools/rules_reader_template.html`,
`tools/rules_reader.css`, and `tools/rules_reader.js`. The generator changes
none of the documents it reads.
