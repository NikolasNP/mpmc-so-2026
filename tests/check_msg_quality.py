"""Relatório reproduzível das funções do integrante 3; sem alterar fontes."""

from collections import defaultdict
import importlib.metadata
import json
import os
from pathlib import Path
import re
import subprocess

import lizard


ROOT = Path(__file__).resolve().parents[1]
CLANG = os.environ.get("MSG_CLANG", "clang")
TIDY = os.environ.get("MSG_CLANG_TIDY", "clang-tidy")
LIMIT = 10
INTEGRATION_HELPERS = {"inicializar_filas_msg", "limpar_filas_msg"}
FLAGS = ["-std=c11", "-D_POSIX_C_SOURCE=200809L", "-Iinclude"]


def execute(arguments):
    return subprocess.run(
        arguments, cwd=ROOT, check=True, text=True, capture_output=True
    )


def compiler_flags(source):
    flags = list(FLAGS)
    if source.name == "mpmc.c":
        flags += ["-include", "tests/mpmc_stubs.h"]
    return flags


def walk(node):
    yield node
    for child in node.get("inner", []):
        yield from walk(child)


def call_graph(source, names):
    result = execute([
        CLANG, *compiler_flags(source), "-Xclang", "-ast-dump=json",
        "-fsyntax-only", str(source),
    ])
    graph = {}
    for definition in json.loads(result.stdout).get("inner", []):
        if definition.get("kind") != "FunctionDecl":
            continue
        if definition.get("name") not in names:
            continue
        bodies = [item for item in definition.get("inner", [])
                  if item.get("kind") == "CompoundStmt"]
        if not bodies:
            continue
        calls = set()
        for node in walk(bodies[0]):
            if node.get("kind") != "CallExpr":
                continue
            for reference in walk(node["inner"][0]):
                declaration = reference.get("referencedDecl", {})
                if declaration.get("kind") == "FunctionDecl":
                    calls.add(declaration["name"])
        calls.discard("__errno_location")
        graph[definition["name"]] = calls
    return graph


def cognitive_scores(source):
    configuration = {"CheckOptions": {
        "readability-function-cognitive-complexity.Threshold": 0,
        "readability-function-cognitive-complexity.DescribeBasicIncrements": False,
    }}
    result = execute([
        TIDY, str(source), "-checks=-*,readability-function-cognitive-complexity",
        "-config=" + json.dumps(configuration), "--", *compiler_flags(source),
    ])
    findings = re.findall(
        r"function '([^']+)' has cognitive complexity of (\d+)",
        result.stdout + result.stderr,
    )
    return {name: int(score) for name, score in findings}


def main():
    graphs = {}
    analyses = {}
    for source in sorted((ROOT / "src").glob("*.c")):
        functions = lizard.analyze_file(str(source)).function_list
        if not functions:
            continue
        analyses[source.name] = functions
        graphs[source.name] = call_graph(source, {item.name for item in functions})

    callers = defaultdict(set)
    for filename, graph in graphs.items():
        for caller, callees in graph.items():
            for callee in callees:
                callers[callee].add(f"{filename}:{caller}")

    report = [
        "# Qualidade do módulo msg", "",
        f"Lizard {importlib.metadata.version('lizard')}; "
        f"clang-tidy {importlib.metadata.version('clang-tidy')}. Limites: {LIMIT}.", "",
        "Fan-in: chamadores diretos distintos no código de produção atual. "
        "Fan-out: funções chamadas diretamente, incluindo libc/IPC, sem a expansão de errno.", "",
        "| Função | McCabe | Cognitiva | Fan-in | Fan-out | Chamadas |",
        "|---|---:|---:|---:|---:|---|",
    ]
    violations = []
    for filename in ("msg_mod.c", "mpmc.c"):
        scores = cognitive_scores(ROOT / "src" / filename)
        for function in analyses[filename]:
            name = function.name
            if filename == "mpmc.c" and name not in INTEGRATION_HELPERS:
                continue
            cyclomatic = function.cyclomatic_complexity
            cognitive = scores.get(name, 0)
            callees = graphs[filename][name]
            report.append(
                f"| `{name}` | {cyclomatic} | {cognitive} | {len(callers[name])} | "
                f"{len(callees)} | {', '.join(sorted(callees)) or '—'} |"
            )
            if cyclomatic > LIMIT or cognitive > LIMIT:
                violations.append(name)

    report += ["", "Escopo dos limites: módulo msg e dois auxiliares novos do principal. "
               "O shell e as funções preexistentes não são reestruturados nesta entrega."]
    output = ROOT / "build" / "msg-quality.md"
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("\n".join(report) + "\n", encoding="utf-8")
    print("\n".join(report))
    if violations:
        raise SystemExit("Limite excedido: " + ", ".join(violations))


if __name__ == "__main__":
    main()
