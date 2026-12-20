#!/usr/bin/env python3
"""Testes locais dos manifestos e da identificação, sem conectar uma placa."""
import json
import contextlib
import io
import sys
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import placa
import instalar
import restaurar


class InstalacaoTest(unittest.TestCase):
    def test_release(self):
        self.assertEqual(placa.verificar_release()["versao"], "M2.8")

    def test_imagem_alterada(self):
        with tempfile.TemporaryDirectory() as temp:
            raiz = Path(temp)
            pasta = raiz / "release"
            pasta.mkdir()
            manifesto = placa.verificar_release()
            for nome in placa.IMAGENS:
                (pasta / nome).write_bytes((placa.RAIZ / "release" / nome).read_bytes())
            (pasta / "manifesto.json").write_text(json.dumps(manifesto))
            with (pasta / "lume_interface.bin").open("ab") as arquivo:
                arquivo.write(b"x")
            with self.assertRaises(ValueError):
                placa.verificar_release(raiz)

    def test_identificacao(self):
        info = "Detected flash size: 16MB\nMAC: 00:11:22:33:44:55"
        seguro = "Secure Boot: Disabled\nFlash Encryption: Disabled"
        with patch.object(placa, "comando", side_effect=[seguro, info]):
            self.assertEqual(placa.identificar("teste"), "00:11:22:33:44:55")
        with patch.object(placa, "comando", return_value="Secure Boot: Enabled"):
            with self.assertRaises(RuntimeError):
                placa.identificar("teste")
        with patch.object(placa, "comando", side_effect=[seguro, info.replace("16MB", "8MB")]):
            with self.assertRaises(RuntimeError):
                placa.identificar("teste")

    def test_layout(self):
        manifesto = placa.verificar_release()
        with tempfile.TemporaryDirectory() as temp:
            arquivo = Path(temp) / "flash.bin"
            with arquivo.open("wb") as f:
                for nome in ("partition-table.bin", "model.bin"):
                    f.seek(placa.IMAGENS[nome][0])
                    f.write((placa.RAIZ / "release" / nome).read_bytes())
            self.assertTrue(placa.layout_compativel(arquivo, manifesto))
            with arquivo.open("r+b") as f:
                f.seek(placa.IMAGENS["model.bin"][0])
                f.write(b"alterado")
            self.assertFalse(placa.layout_compativel(arquivo, manifesto))

    def test_fluxo_instalacao_e_restauracao(self):
        with tempfile.TemporaryDirectory() as temp:
            flash = bytearray(b"\xff" * placa.FLASH_BYTES)
            for nome, (offset, _) in placa.IMAGENS.items():
                dados = (placa.RAIZ / "release" / nome).read_bytes()
                flash[offset:offset + len(dados)] = dados
            original = bytes(flash)
            escritas = []

            def comando_falso(porta, args):
                if args[0] == "read_flash":
                    Path(args[3]).write_bytes(flash)
                elif args[0] == "write_flash":
                    escritas.append(args)
                else:
                    self.fail("Comando inesperado")

            with patch.object(instalar, "identificar", return_value="00:11:22:33:44:55"), \
                 patch.object(instalar, "comando", side_effect=comando_falso), \
                 patch.object(sys, "argv", ["instalar.py", "--porta", "teste", "--backups", temp, "--somente-app"]), \
                 patch("builtins.input", side_effect=["ES3C28P", "GRAVAR"]), \
                 contextlib.redirect_stdout(io.StringIO()):
                instalar.main()
            self.assertEqual(len(escritas), 1)
            self.assertIn(str(placa.RAIZ / "release" / "lume_interface.bin"), escritas[0])
            pasta = next(Path(temp).iterdir())
            self.assertEqual((pasta / "flash.bin").read_bytes(), original)

            with patch.object(restaurar, "identificar", return_value="00:11:22:33:44:55"), \
                 patch.object(restaurar, "comando", side_effect=comando_falso), \
                 patch.object(sys, "argv", ["restaurar.py", "--porta", "teste", "--backup", str(pasta)]), \
                 patch("builtins.input", return_value="RESTAURAR"), \
                 contextlib.redirect_stdout(io.StringIO()):
                restaurar.main()
            self.assertEqual(len(escritas), 2)
            self.assertIn(str((pasta / "flash.bin").resolve()), escritas[1])

    def test_cancelamento_nao_grava(self):
        with tempfile.TemporaryDirectory() as temp:
            def comando_falso(porta, args):
                self.assertEqual(args[0], "read_flash")
                Path(args[3]).write_bytes(b"\xff" * placa.FLASH_BYTES)
            with patch.object(instalar, "identificar", return_value="00:11:22:33:44:55"), \
                 patch.object(instalar, "comando", side_effect=comando_falso), \
                 patch.object(sys, "argv", ["instalar.py", "--porta", "teste", "--backups", temp]), \
                 patch("builtins.input", side_effect=["ES3C28P", ""]), \
                 contextlib.redirect_stdout(io.StringIO()):
                instalar.main()


if __name__ == "__main__":
    unittest.main()
