// The grammar names exactly the compiler's keywords (spec/tooling.md §2.4): the words of
// src/syntax/token.cee's keywordAt, spelled by its keywordText. A clause's words are not keywords (ADR 0440): the
// grammar has them in a pattern of their own, which takes them only where a clause begins.
import { readFileSync } from "node:fs";
import { expect, test } from "vitest";

const token = readFileSync(new URL("../../../src/syntax/token.cee", import.meta.url), "utf8");
const grammar = JSON.parse(
  readFileSync(new URL("../syntaxes/ceesafe.tmLanguage.json", import.meta.url), "utf8"),
);

const clauses = "^\\s*(requires|ensures|invariant)\\b(?=\\s*\\()";

/** The arms of the `match` in function `name`, as [left, right] pairs of source text. */
function arms(name) {
  const start = token.indexOf(`fn ${name}(`);
  const body = token.slice(start, token.indexOf("\n};", start));
  return [...body.matchAll(/^\s+(\S+) => (.+),$/gm)].map((m) => [m[1], m[2]]);
}

test("the grammar's keywords are the compiler's", () => {
  const text = new Map(arms("keywordText").map(([kind, word]) => [kind, JSON.parse(word)]));
  const compiler = arms("keywordAt").map(([, kind]) => text.get(kind));
  expect(compiler).toHaveLength(46);
  const patterns = grammar.repository.keywords.patterns.map((p) => p.match);
  expect(patterns.filter((match) => match === clauses)).toHaveLength(1);
  const named = patterns
    .filter((match) => match !== clauses)
    .flatMap((match) => {
      const words = /^\\b\(([A-Za-z|]+)\)\\b$/.exec(match);
      expect(words, `${match} is a list of keywords`).not.toBeNull();
      return words[1].split("|");
    });
  expect(named.sort()).toEqual(compiler.sort());
  for (const word of ["requires", "ensures", "invariant"]) expect(compiler).not.toContain(word);
});
