import type { Fight, FighterSnapshot, Issue, IssueCode, Kit, LedgerRow, Report } from "./types.ts";

const CHECKS: { label: string; codes: IssueCode[] }[] = [
  { label: "Every input exists in the kit", codes: ["UNKNOWN_MOVE"] },
  { label: "Tier, requirements, Sky Step limit, throws, interrupts, KOs", codes: ["REQUIREMENT_UNMET"] },
  { label: "Resource costs", codes: ["RESOURCE_BELOW_COST"] },
  { label: "Arena state (sections, cracks, walls)", codes: ["ARENA_CONTRADICTION"] },
  { label: "Startup and landing frames", codes: ["FRAME_MISMATCH"] },
  { label: "Frame advantage", codes: ["ADVANTAGE_MISMATCH"] },
  { label: "Ledger claims (health, guard, Exhaustion, resources, stacks)", codes: ["LEDGER_MISMATCH"] },
  { label: "Follow-ups fit their windows", codes: ["WINDOW_MISS"] },
  { label: "Every attack resolves", codes: ["UNRESOLVED_ATTACK"] },
];

const STATE_WORDS: Record<string, string> = {
  softKD: "soft knockdown", hardKD: "hard knockdown", groundBounce: "ground bounce", wallSplat: "wall splat",
  wallBreak: "wall break", crumple: "crumple", stagger: "stagger", launch: "launch", downed: "downed", latch: "latched",
};
const RES_WORDS: Record<string, string> = { stormCharge: "Storm", airConversions: "Air conv.", gauge: "Gauge", momentum: "M", chronos: "Χρόνος" };

const esc = (s: string) => s.replace(/\|/g, "\\|");
const code = (s: string) => "`" + s.replace(/`/g, "") + "`";
const sentenceCase = (s: string) => s.charAt(0).toUpperCase() + s.slice(1);
const words = (s: string) => s.replace(/\b(softKD|hardKD|groundBounce|wallSplat|wallBreak|downed)\b/g, m => STATE_WORDS[m] ?? m);
const resWord = (k: string) => RES_WORDS[k] ?? sentenceCase(k);

function where(i: Issue): string {
  if (i.round === 0) return "Whole fight";
  if (i.step == null) return i.roundName ?? `Round ${i.round}`;
  const who = i.actor && i.actor !== "—" ? ` ${i.actor}` : "";
  const input = i.input && i.input !== "—" ? ` ${code(i.input)}` : "";
  return `#${i.step}${who}${input}${i.inferred ? " ≈" : ""}`;
}

/** "f+1 blocked" on an f+1 row reads as "Blocked". */
function resultText(input: string, result: string): string {
  if (!result) return "—";
  const tokens = input.split(",").map(t => t.trim());
  const parts = result.split("; ").map(p => {
    for (const t of tokens) if (p.startsWith(t + " ")) return p.slice(t.length + 1);
    return p === tokens.at(-1) ? "" : p;
  }).filter(Boolean);
  const text = parts.join("; ").replace(/; → /g, " → ");
  return text ? esc(sentenceCase(words(text))) : "—";
}

// ---------- columns: individuals, plus one summary column per group ----------
type Col = { kind: "one"; id: string; name: string } | { kind: "group"; group: string; ids: string[] };

function columns(snap: Record<string, FighterSnapshot>): Col[] {
  const cols: Col[] = [];
  const seen = new Map<string, { kind: "group"; group: string; ids: string[] }>();
  for (const [id, s] of Object.entries(snap)) {
    if (s.group) {
      let g = seen.get(s.group);
      if (!g) { g = { kind: "group", group: s.group, ids: [] }; seen.set(s.group, g); cols.push(g); }
      g.ids.push(id);
    } else cols.push({ kind: "one", id, name: s.name });
  }
  return cols;
}

function oneCell(s: FighterSnapshot, prev: FighterSnapshot | undefined): string {
  const b = (now: number, was: number | undefined) => (prev && now !== was ? `**${now}**` : String(now));
  const nums = [b(s.health, prev?.health), b(s.guard, prev?.guard), b(s.exhaustion, prev?.exhaustion)].join(" · ");
  const res = Object.entries(s.resources).map(([k, v]) => `${resWord(k)} ${b(v, prev?.resources[k])}`);
  const stacks = Object.entries(s.stacks).map(([k, v]) => `${resWord(k)} ${b(v, prev?.stacks[k])}`);
  const tags: string[] = [];
  for (const c of s.conditions) if (!prev?.conditions.includes(c)) tags.push(`now ${c}`);
  for (const st of s.inStates) if (!prev?.inStates.includes(st)) tags.push(`enters ${st}`);
  for (const st of prev?.inStates ?? []) if (!s.inStates.includes(st)) tags.push(`leaves ${st}`);
  if (prev && s.tier !== prev.tier) tags.push(`Tier ${s.tier}`);
  if (s.layer && s.layer !== prev?.layer) tags.push(`Layer ${s.layer}`);
  if (s.state) tags.push(STATE_WORDS[s.state] ?? s.state);
  return [nums, ...res, ...stacks].join(" · ") + (tags.length ? ` _${tags.join(", ")}_` : "");
}

function groupCell(ids: string[], snap: Record<string, FighterSnapshot>, prev: Record<string, FighterSnapshot> | undefined): string {
  const out = ids.filter(id => snap[id].ko).length;
  const outBefore = prev ? ids.filter(id => prev[id].ko).length : out;
  const head = out !== outBefore ? `**${out} out**` : `${out} out`;
  const notes: string[] = [];
  for (const id of ids) {
    const s = snap[id], p = prev?.[id];
    if (s.ko && !p?.ko) notes.push(`${s.name} ✕`);
    else if (!s.ko && s.state && s.state !== p?.state) notes.push(`${s.name} ${STATE_WORDS[s.state] ?? s.state}`);
  }
  return notes.length ? `${head} · ${notes.join(", ")}` : head;
}

function header(col: Col): string {
  if (col.kind === "group") return `${col.group}<br><sub>out · changes</sub>`;
  return `${col.name}<br><sub>HP · Guard · Exh</sub>`;
}

function summary(s: FighterSnapshot): string {
  const res = Object.entries(s.resources).map(([k, v]) => `${resWord(k)} ${v}`);
  const stacks = Object.entries(s.stacks).map(([k, v]) => `${resWord(k)} ${v}`);
  const tags = [...s.conditions, ...s.inStates, ...(s.layer ? [`Layer ${s.layer}`] : []), ...(s.ko ? [s.state ?? "down"] : [])];
  return [`Tier ${s.tier}`, `${s.health} HP`, `${s.guard} guard`, `${s.exhaustion} Exh`, ...res, ...stacks, ...tags].join(" · ");
}

const groupSummary = (ids: string[], snap: Record<string, FighterSnapshot>) =>
  `${ids.length} total · ${ids.filter(id => snap[id].ko).length} out`;

export function formatMarkdown(r: Report, _kits: Record<string, Kit>, fight: Fight, checkedOn = new Date().toLocaleDateString("en-CA")): string {
  const out: string[] = [];
  const cols = columns(r.final);
  const errorSteps = new Set(r.errors.filter(e => e.step != null).map(e => `${e.round}:${e.step}`));
  const anyInferred = r.rounds.some(rd => rd.rows.some(x => x.inferred));

  // ---- title ----
  out.push(`# ${fight.title}`);
  const meta = [
    fight.no != null ? `Fight Ledger No. ${fight.no}` : null,
    fight.source?.outcome ? `Outcome: ${fight.source.outcome}` : null,
    fight.source?.url ? `[Notion](${fight.source.url})` : null,
    `Checked ${checkedOn}`,
  ].filter(Boolean);
  out.push("", meta.join(" · "), "");
  if (fight.status === "DRAFT") out.push(`> ⚠️ **DRAFT fixture.** ${fight.draftNote ?? "Transcribed without beat tables."}`, "");

  // ---- verdict ----
  const byCode = new Map<IssueCode, number>();
  for (const e of r.errors) byCode.set(e.code, (byCode.get(e.code) ?? 0) + 1);
  const illegalBeats = new Set(r.errors.map(e => `${e.round}:${e.step ?? "-"}`)).size;
  if (r.pass) {
    out.push(`> **✅ Legal.** Every beat checks out under the current kits${r.warnings.length ? `, with ${r.warnings.length} open rule(s) noted below` : ""}.`);
  } else {
    const kinds = [...byCode.entries()].map(([c, n]) => `${CHECKS.find(k => k.codes.includes(c))?.label ?? c} (${n})`);
    const clean = CHECKS.filter(c => c.codes.every(k => !byCode.has(k)) && c.codes.some(k => ["LEDGER_MISMATCH", "ARENA_CONTRADICTION"].includes(k)));
    out.push(`> **❌ Not legal yet: ${illegalBeats} beat${illegalBeats === 1 ? "" : "s"} break${illegalBeats === 1 ? "s" : ""} the rules.** ${kinds.join("; ")}.`);
    if (clean.length) out.push(`> Everything else checks out, including ${clean.map(c => c.label.toLowerCase()).join(" and ")}.`);
  }
  out.push("");

  // ---- checks ----
  out.push("| Check | Result |", "| --- | --- |");
  for (const c of CHECKS) {
    const n = c.codes.reduce((a, k) => a + (byCode.get(k) ?? 0), 0);
    out.push(`| ${c.label} | ${n ? `❌ ${n}` : "✅"} |`);
  }
  out.push("");

  // ---- problems ----
  if (r.errors.length) {
    out.push("## Problems", "");
    if (r.errors.some(e => e.inferred)) out.push("≈ = the beat's input was inferred from prose, so the problem may be in the transcription.", "");
    out.push("| Beat | Phase | Problem |", "| --- | --- | --- |");
    for (const e of r.errors) out.push(`| ${where(e)} | ${e.roundName ?? ""} | ${esc(e.message.replace(/\.$/, ""))} |`);
    out.push("");
  }

  // ---- open rules ----
  if (r.warnings.length) {
    out.push("## Open rules", "", "Not errors. The rules don't define these yet, so the validator can't check them.", "");
    for (const w of r.warnings) out.push(`- **${where(w)}**: ${w.message}`);
    out.push("");
  }

  // ---- start → end ----
  out.push("## Start → end", "", "| Fighter | Start | End |", "| --- | --- | --- |");
  for (const c of cols) {
    if (c.kind === "one") out.push(`| ${c.name} | ${summary(r.start[c.id])} | ${summary(r.final[c.id])} |`);
    else out.push(`| ${c.group} | ${groupSummary(c.ids, r.start)} | ${groupSummary(c.ids, r.final)} |`);
  }
  const lastArena = r.rounds.at(-1)?.rows.at(-1)?.arena;
  if (lastArena) out.push("", `Arena at the end: ${lastArena}`);
  out.push("");

  // ---- beat by beat ----
  out.push("## Beat by beat", "", `Bold = changed on that beat. ❌ = a problem listed above.${anyInferred ? " ≈ = input inferred from prose." : ""}`, "");
  let prev: Record<string, FighterSnapshot> = r.start;
  r.rounds.forEach((round, ri) => {
    out.push(`### ${ri + 1} · ${round.name}`, "");
    const startBits = cols.map(c => c.kind === "one" ? `${c.name}: ${summary(prev[c.id])}` : `${c.group}: ${groupSummary(c.ids, prev)}`);
    out.push(`Start: ${startBits.join(" · ")}  `);
    out.push(`Arena: ${round.startArena || "—"}`, "");
    out.push(`| # | Who | Input | Result | ${cols.map(header).join(" | ")} | Note |`);
    out.push(`| --- | --- | --- | --- | ${cols.map(() => "---").join(" | ")} | --- |`);
    for (const row of round.rows) {
      out.push(rowLine(row, cols, prev, errorSteps));
      prev = row.fighters;
    }
    const endArena = round.rows.at(-1)?.arena;
    out.push("");
    if (endArena && endArena !== round.startArena) out.push(`Arena after: ${endArena}`, "");
    if (round.end) out.push(`_${round.end}_`, "");
  });

  return out.join("\n");
}

function rowLine(row: LedgerRow, cols: Col[], prev: Record<string, FighterSnapshot>, errorSteps: Set<string>): string {
  const flag = errorSteps.has(`${row.round}:${row.step}`) ? "❌ " : "";
  const inf = row.inferred ? " ≈" : "";
  const cells = cols.map(c => c.kind === "one" ? oneCell(row.fighters[c.id], prev[c.id]) : groupCell(c.ids, row.fighters, prev));
  return `| ${flag}${row.step}${inf} | ${row.actor} | ${row.input === "—" ? "—" : code(row.input)} | ${resultText(row.input, row.result)} | ${cells.join(" | ")} | ${esc(row.note ?? "")} |`;
}
