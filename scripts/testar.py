#!/usr/bin/env python3
"""Executa os testes C no computador e os testes dos arquivos de instalação."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

RAIZ = Path(__file__).resolve().parents[1]
FW = RAIZ / "firmware"
CASOS = [
    ("alert_tone", ["alert_tone"], "stubs"),
    ("audio_levels", ["audio_levels"], "stubs"),
    ("battery", ["battery_math"], "stubs"),
    ("calculator", ["calculator"], "stubs"),
    ("canvas_accent", ["canvas"], "stubs"),
    ("local_words", ["local_words", "wav"], "stubs"),
    ("melody", ["melody"], "stubs"),
    ("session", ["session", "vad"], "stubs"),
    ("time_intent", ["time_intent"], "stubs"),
    ("time_service", ["time_service"], "time_stubs"),
    ("ui", ["ui", "canvas", "mascote"], "stubs"),
    ("wake", ["wake"], "wake_stubs"),
    ("wav", ["wav"], "stubs"),
]


def main():
    compilador = shlex.split(os.environ.get("CC", "cc"))
    with tempfile.TemporaryDirectory(prefix="lume-testes-") as temp:
        for nome, fontes, stubs in CASOS:
            saida = str(Path(temp) / nome)
            cmd = [*compilador, "-std=c11", "-Wall", "-Wextra", "-Werror",
                   "-I", str(FW / "tests" / stubs), "-I", str(FW / "main"),
                   *(str(FW / "main" / (f + ".c")) for f in fontes),
                   str(FW / "tests" / ("test_" + nome + ".c")), "-lm", "-o", saida]
            subprocess.run(cmd, check=True)
            subprocess.run([saida], check=True)
    subprocess.run([sys.executable, str(RAIZ / "scripts" / "testar_instalacao.py")], check=True)


if __name__ == "__main__":
    main()
