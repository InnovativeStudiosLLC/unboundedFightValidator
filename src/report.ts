import type { FighterSnapshot, Issue, Kit, Report } from "./types.ts";

const loc = (i: Issue) => (i.inferred ? "≈ " : "") + locBase(i);
const locBase = (i: Issue) =>
  i.round === 0 ? "fight" : `R${i.round} ${i.roundName}${i.step != null ? ` · #${i.step}` : ""}${i.actor ? ` ${i.actor}` : ""}${i.input ? ` ${i.input}` : ""}`;

function cell(s: FighterSnapshot): string {
  const extra = [...Object.entries(s.resources).map(([k, v]) => `${k[0].toUpperCase()}${v}`), ...Object.entries(s.stacks).map(([k, v]) => `${k}${v}`)].join(" ");
  const tags = [...s.conditions, ...(s.state ? [s.state] : [])].join(",");
  return `${String(s.health).padStart(3)} ${String(s.guard).padStart(3)} ${String(s.exhaustion).padStart(3)}${extra ? ` ${extra}` : ""}${s.layer ? ` L${s.layer}` : ""}${tags ? ` [${tags}]` : ""}`;
}

export function formatReport(r: Report, kits: Record<string, Kit>, opts: { ledger?: boolean } = {}): string {
  const out: string[] = [];
  const ids = Object.keys(r.final).filter(id => !r.final[id].group);
  const groups = [...new Set(Object.values(r.final).map(s => s.group).filter((g): g is string => !!g))];
  const members = (g: string) => Object.keys(r.final).filter(id => r.final[id].group === g);
  const gcell = (g: string, snap: Record<string, FighterSnapshot>) => `${members(g).filter(id => snap[id].ko).length}/${members(g).length} out`;
  const nm = (id: string) => r.final[id]?.name ?? kits[id]?.character ?? id;
  out.push(`FIGHT  ${r.fight}`);
  out.push(`RESULT ${r.pass ? "PASS" : "FAIL"} — ${r.errors.length} error(s), ${r.warnings.length} warning(s)`);
  out.push("");
  if (r.errors.length) {
    out.push("ERRORS");
    for (const e of r.errors) out.push(`  ✗ ${e.code.padEnd(20)} ${loc(e)} — ${e.message}`);
    out.push("");
  }
  if (r.warnings.length) {
    out.push("WARNINGS");
    for (const w of r.warnings) out.push(`  ! ${w.code.padEnd(20)} ${loc(w)} — ${w.message}`);
    out.push("");
  }
  if (opts.ledger !== false) {
    out.push("LEDGERS  (per fighter: health guard exhaustion, then resources, layer and [conditions,state])");
    for (const [ri, round] of r.rounds.entries()) {
      out.push("");
      out.push(`── Round ${ri + 1} · ${round.name} ${"─".repeat(Math.max(0, 50 - round.name.length))}`);
      out.push(`  ${"#".padEnd(4)}${"actor".padEnd(6)}${"input".padEnd(12)}${ids.map(id => nm(id).padEnd(30)).join("")}${groups.map(g => g.padEnd(14)).join("")}result`);
      for (const row of round.rows) {
        out.push(`  ${String(row.step).padEnd(4)}${row.actor.slice(0, 5).padEnd(6)}${row.input.slice(0, 11).padEnd(12)}${ids.map(id => cell(row.fighters[id]).padEnd(30)).join("")}${groups.map(g => gcell(g, row.fighters).padEnd(14)).join("")}${row.result}`);
      }
      const last = round.rows.at(-1);
      if (last) {
        out.push(`  end of round: ${[...ids.map(id => `${nm(id)} ${cell(last.fighters[id]).trim()}`), ...groups.map(g => `${g} ${gcell(g, last.fighters)}`)].join(" | ")}`);
        out.push(`  arena: ${last.arena || "—"}`);
      }
      if (round.end) out.push(`  ${round.end}`);
    }
    out.push("");
  }
  out.push("FINAL");
  for (const id of ids) out.push(`  ${nm(id).padEnd(8)} ${cell(r.final[id]).trim()}`);
  for (const g of groups) out.push(`  ${g.padEnd(8)} ${gcell(g, r.final)}`);
  return out.join("\n");
}
