#!/usr/bin/env python3
"""Envia a configuração pela USB sem exibir senha ou chave."""
import argparse
import getpass
import json
import sys
import time

import serial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--porta", required=True)
    args = parser.parse_args()
    if not sys.stdin.isatty() or not sys.stderr.isatty():
        raise RuntimeError("Execute em um terminal interativo para ocultar os dados.")
    ssid = input("Nome da rede Wi-Fi (SSID) ").strip()
    senha = getpass.getpass("Senha do Wi-Fi (Enter para rede aberta) ")
    chave = getpass.getpass("Chave da API Gemini ")
    if not 1 <= len(ssid.encode()) <= 32 or (senha and not 8 <= len(senha.encode()) <= 63):
        raise RuntimeError("Dados da rede inválidos.")
    if not chave or len(chave.encode()) > 255:
        raise RuntimeError("Chave inválida.")
    mensagem = ("LUMESET1 " + json.dumps(
        {"ssid": ssid, "password": senha, "key": chave},
        ensure_ascii=False, separators=(",", ":")) + "\n").encode()
    if len(mensagem) > 1023:
        raise RuntimeError("Configuração muito longa.")
    porta = serial.Serial(port=None, baudrate=115200, timeout=0.3, write_timeout=5)
    porta.dtr = False
    porta.rts = False
    porta.port = args.porta
    try:
        porta.open()
        time.sleep(0.5)
        porta.reset_input_buffer()
        porta.write(mensagem)
        porta.flush()
        resposta = bytearray()
        limite = time.monotonic() + 20
        while time.monotonic() < limite:
            resposta.extend(porta.read(256))
            if b"LUME_CONFIG_OK" in resposta:
                print("Configuração salva. O Lume está reiniciando.")
                return
            if b"LUME_CONFIG_INVALID" in resposta or b"LUME_CONFIG_ERROR" in resposta:
                raise RuntimeError("A placa recusou a configuração.")
            if len(resposta) > 8192:
                del resposta[:-1024]
        raise RuntimeError("Sem confirmação. Confira a porta e o firmware.")
    finally:
        porta.close()


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as erro:
        sys.exit(str(erro))
    except (OSError, serial.SerialException):
        sys.exit("Falha na conexão USB. Confira a porta e feche o monitor serial.")
