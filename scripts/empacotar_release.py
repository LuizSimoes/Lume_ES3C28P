#!/usr/bin/env python3
"""Atualiza as imagens do release a partir de firmware/build."""
import json
import shutil

from placa import IMAGENS, RAIZ, sha256, verificar_release

ORIGENS = {
    "bootloader.bin": "bootloader/bootloader.bin",
    "partition-table.bin": "partition_table/partition-table.bin",
    "lume_interface.bin": "lume_interface_m2_8.bin",
    "model.bin": "srmodels/srmodels.bin",
}


def main():
    build = RAIZ / "firmware" / "build"
    pasta = RAIZ / "release"
    for nome, origem in ORIGENS.items():
        arquivo = build / origem
        if not arquivo.is_file() or not 0 < arquivo.stat().st_size <= IMAGENS[nome][1]:
            raise SystemExit("Imagem de build inválida: " + origem)
    imagens = {}
    for nome, origem in ORIGENS.items():
        shutil.copyfile(build / origem, pasta / nome)
        imagens[nome] = {"offset": IMAGENS[nome][0], "tamanho": (pasta / nome).stat().st_size,
                         "sha256": sha256(pasta / nome)}
    dados = {"placa": "ES3C28P", "versao": "M2.8", "esp_idf": "5.5.4", "imagens": imagens}
    (pasta / "manifesto.json").write_text(json.dumps(dados, indent=2) + "\n", encoding="utf-8")
    verificar_release()
    print("Release atualizado e conferido.")


if __name__ == "__main__":
    main()
