#!/usr/bin/env python3
"""Restaura uma cópia integral da flash na mesma placa."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from placa import FLASH_BYTES, comando, identificar, sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--porta", required=True)
    parser.add_argument("--backup", required=True, type=Path, help="Pasta do backup privado")
    args = parser.parse_args()
    dados = json.loads((args.backup / "manifesto.json").read_text(encoding="utf-8"))
    imagem = args.backup / "flash.bin"
    if (dados.get("placa") != "ES3C28P" or dados.get("tamanho") != FLASH_BYTES or
            imagem.stat().st_size != FLASH_BYTES or dados.get("sha256") != sha256(imagem)):
        raise RuntimeError("Backup inválido ou alterado.")
    if identificar(args.porta) != dados.get("mac"):
        raise RuntimeError("A placa não corresponde ao backup.")
    print("A restauração substituirá toda a flash, inclusive as configurações atuais.")
    if input("Digite RESTAURAR para continuar ou pressione Enter para cancelar: ").strip() != "RESTAURAR":
        print("Cancelado.")
        return
    if identificar(args.porta) != dados.get("mac"):
        raise RuntimeError("A placa foi trocada. Restauração bloqueada.")
    comando(args.porta, ["write_flash", "--flash_mode", "keep", "--flash_freq", "keep",
                         "--flash_size", "keep", "0x0", str(imagem.resolve())])
    print("Restauração concluída.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as erro:
        sys.exit("Falha: " + str(erro))
