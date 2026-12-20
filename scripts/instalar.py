#!/usr/bin/env python3
"""Instalação completa ou atualização do aplicativo na ES3C28P."""
import argparse
from datetime import datetime
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from placa import (FLASH_BYTES, argumentos_gravacao, comando, identificar,
                   layout_compativel, listar_portas, sha256, verificar_release)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--porta", help="Porta serial da placa")
    parser.add_argument("--listar-portas", action="store_true")
    parser.add_argument("--somente-app", action="store_true",
                        help="Atualiza o aplicativo se tabela e modelo já forem iguais")
    parser.add_argument("--backups", type=Path, default=Path.home() / "Lume-backups")
    args = parser.parse_args()
    if args.listar_portas:
        listar_portas()
        return
    if not args.porta:
        parser.error("informe --porta ou use --listar-portas")
    manifesto = verificar_release()
    mac = identificar(args.porta)
    if input("Confirme que a placa conectada é uma ES3C28P. Digite ES3C28P: ").strip() != "ES3C28P":
        print("Cancelado.")
        return
    os.umask(0o077)
    args.backups.mkdir(parents=True, exist_ok=True, mode=0o700)
    pasta = Path(tempfile.mkdtemp(prefix="es3c28p-", dir=args.backups))
    backup = pasta / "flash.bin"
    print("Lendo backup privado da flash em", pasta, flush=True)
    comando(args.porta, ["read_flash", "0x0", hex(FLASH_BYTES), str(backup)])
    if backup.stat().st_size != FLASH_BYTES:
        raise RuntimeError("Backup incompleto. Nenhuma gravação foi iniciada.")
    backup.chmod(0o600)
    dados = {"placa": "ES3C28P", "mac": mac, "tamanho": FLASH_BYTES,
             "sha256": sha256(backup), "data": datetime.now().isoformat(timespec="seconds")}
    (pasta / "manifesto.json").write_text(json.dumps(dados, indent=2) + "\n", encoding="utf-8")
    print("Backup concluído. Ele pode conter credenciais. Guarde-o em local privado.")
    if args.somente_app and not layout_compativel(backup, manifesto):
        raise RuntimeError("Tabela ou modelo diferentes do release. Atualização somente do app bloqueada.")
    modo = ("lume_interface.bin",) if args.somente_app else (
        "bootloader.bin", "partition-table.bin", "lume_interface.bin", "model.bin")
    print("Modo:", "somente aplicativo" if args.somente_app else "instalação completa")
    if input("Digite GRAVAR para continuar ou pressione Enter para cancelar: ").strip() != "GRAVAR":
        print("Cancelado. Backup mantido em", pasta)
        return
    if identificar(args.porta) != mac:
        raise RuntimeError("A placa foi trocada. Gravação bloqueada.")
    comando(args.porta, argumentos_gravacao(modo))
    print("Gravação concluída. Backup privado em", pasta)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as erro:
        sys.exit("Falha: " + str(erro))
