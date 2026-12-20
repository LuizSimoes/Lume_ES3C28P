"""Verificação de imagens e comunicação com o gravador da ESP32-S3."""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import sys

RAIZ = Path(__file__).resolve().parents[1]
FLASH_BYTES = 16 * 1024 * 1024
IMAGENS = {
    "bootloader.bin": (0x000000, 0x8000),
    "partition-table.bin": (0x008000, 0x1000),
    "lume_interface.bin": (0x010000, 0x400000),
    "model.bin": (0x410000, 0x100000),
}


def sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as arquivo:
        for bloco in iter(lambda: arquivo.read(1024 * 1024), b""):
            digest.update(bloco)
    return digest.hexdigest()


def verificar_release(raiz=RAIZ):
    pasta = raiz / "release"
    manifesto = json.loads((pasta / "manifesto.json").read_text(encoding="utf-8"))
    if manifesto.get("placa") != "ES3C28P" or set(manifesto["imagens"]) != set(IMAGENS):
        raise ValueError("Manifesto de release inválido.")
    for nome, (offset, limite) in IMAGENS.items():
        item = manifesto["imagens"][nome]
        arquivo = pasta / nome
        tamanho = arquivo.stat().st_size
        if (item["offset"] != offset or item["tamanho"] != tamanho or
                not 0 < tamanho <= limite or item["sha256"] != sha256(arquivo)):
            raise ValueError("Imagem inválida ou alterada: " + nome)
    return manifesto


def comando(porta, argumentos, capturar=False):
    cmd = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", porta, *argumentos]
    if capturar:
        resultado = subprocess.run(cmd, capture_output=True, text=True)
        if resultado.returncode:
            raise RuntimeError("Falha ao consultar a placa. Confira USB, porta e modo de gravação.")
        return resultado.stdout + "\n" + resultado.stderr
    subprocess.run(cmd, check=True)


def identificar(porta):
    seguranca = comando(porta, ["--no-stub", "get_security_info"], capturar=True)
    if not re.search(r"Secure Boot:\s*Disabled", seguranca, re.I):
        raise RuntimeError("Secure Boot ativo ou estado desconhecido. Gravação bloqueada.")
    if not re.search(r"Flash Encryption:\s*Disabled", seguranca, re.I):
        raise RuntimeError("Criptografia de flash ativa ou estado desconhecido. Gravação bloqueada.")
    info = comando(porta, ["flash_id"], capturar=True)
    if not re.search(r"Detected flash size:\s*16MB\b", info, re.I):
        raise RuntimeError("A placa precisa ter 16 MB de flash.")
    mac = re.search(r"MAC:\s*([0-9a-f]{2}(?::[0-9a-f]{2}){5})", info, re.I)
    if not mac:
        raise RuntimeError("Não foi possível identificar a placa.")
    return mac.group(1).lower()


def listar_portas():
    from serial.tools import list_ports
    portas = list(list_ports.comports())
    if not portas:
        print("Nenhuma porta serial encontrada.")
    for porta in portas:
        print(porta.device, porta.description)


def argumentos_gravacao(imagens):
    args = ["write_flash", "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "16MB"]
    for nome in imagens:
        args.extend([hex(IMAGENS[nome][0]), str(RAIZ / "release" / nome)])
    return args


def layout_compativel(backup, manifesto):
    with Path(backup).open("rb") as arquivo:
        for nome in ("partition-table.bin", "model.bin"):
            offset = IMAGENS[nome][0]
            tamanho = manifesto["imagens"][nome]["tamanho"]
            arquivo.seek(offset)
            digest = hashlib.sha256(arquivo.read(tamanho)).hexdigest()
            if digest != manifesto["imagens"][nome]["sha256"]:
                return False
    return True
