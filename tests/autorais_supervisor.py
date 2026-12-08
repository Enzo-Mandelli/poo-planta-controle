"""Testes autorais dos objetos Python do supervisório (sem abrir o Streamlit)."""

from datetime import datetime, timedelta, timezone
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from planta.simulador import Planta, gravar_json
from supervisor.diagnostico import DiagnosticoAquisicao
from supervisor.dominio import ErroTelemetria, Telemetria
from supervisor.leitor import LeitorTelemetria
from supervisor.repositorio import RepositorioHistorico


def exemplo(ciclo=12, sessao="s1"):
    """telemetria válida no formato que o controlador grava"""
    return {
        "versao": 1, "sessao": sessao, "ciclo": ciclo, "timestamp": "2026-10-21T18:00:00Z",
        "leituras": [
            {"tag": "LT-01", "tipo": "nivel", "valor": 48.5, "unidade": "%", "status": "operando"},
            {"tag": "TT-01", "tipo": "temperatura", "valor": 26.2, "unidade": "C", "status": "operando"},
        ],
        "atuadores": {"bomba": 30.0, "aquecedor": 70.0}, "ultimo_comando": 3,
        "erro_comando": None, "motivo_seguro": None, "alarmes": [],
        "comando_solicitado": {"id": 4, "atuadores": {"bomba": 20.0, "aquecedor": 10.0}},
        "politica": "proporcional",
    }


class TestDominio(unittest.TestCase):
    def test_converte_telemetria_valida(self):
        t = Telemetria.de_dict(exemplo())
        self.assertEqual(t.ciclo, 12)
        self.assertEqual(t.leitura("nivel").valor, 48.5)
        self.assertEqual(t.leitura("temperatura").unidade, "C")
        self.assertEqual(t.timestamp, datetime(2026, 10, 21, 18, 0, 0, tzinfo=timezone.utc))

    def test_comando_confirmado_pelo_id(self):
        d = exemplo()
        self.assertFalse(Telemetria.de_dict(d).comando_confirmado())  # pediu 4, planta aceitou 3
        d["ultimo_comando"] = 4
        self.assertTrue(Telemetria.de_dict(d).comando_confirmado())   # planta aceitou o 4

    def test_sensor_em_falha_nao_vira_medicao(self):
        d = exemplo()
        d["leituras"][0]["valor"] = None
        d["leituras"][0]["status"] = "falha"
        self.assertIsNone(Telemetria.de_dict(d).leitura("nivel").valor)

    def test_recusa_telemetria_invalida(self):
        for mudar in [("ciclo", True), ("ciclo", "3"), ("ciclo", 0), ("sessao", ""),
                      ("timestamp", "ontem")]:
            with self.subTest(campo=mudar):
                d = exemplo()
                d[mudar[0]] = mudar[1]
                with self.assertRaises(ErroTelemetria):
                    Telemetria.de_dict(d)
        with self.assertRaises(ErroTelemetria):
            Telemetria.de_dict([])
        with self.assertRaises(ErroTelemetria):
            Telemetria.de_dict({})


class TestLeitor(unittest.TestCase):
    def test_ausente_invalido_e_ok(self):
        with tempfile.TemporaryDirectory() as pasta:
            leitor = LeitorTelemetria(pasta)
            self.assertEqual(leitor.ler().situacao, "ausente")
            (Path(pasta) / "telemetria.json").write_text("{")
            self.assertEqual(leitor.ler().situacao, "invalido")
            (Path(pasta) / "telemetria.json").write_text(json.dumps(exemplo()))
            resultado = leitor.ler()
            self.assertEqual(resultado.situacao, "ok")
            self.assertEqual(resultado.telemetria.ciclo, 12)


class TestDiagnostico(unittest.TestCase):
    def test_limite_de_obsolescencia(self):
        t = Telemetria.de_dict(exemplo())
        d = DiagnosticoAquisicao(limite_s=10)
        self.assertEqual(d.avaliar(t, t.timestamp + timedelta(seconds=10.0)).estado, "atual")
        self.assertEqual(d.avaliar(t, t.timestamp + timedelta(seconds=10.1)).estado, "obsoleta")
        self.assertAlmostEqual(d.avaliar(t, t.timestamp + timedelta(seconds=3)).idade_s, 3.0)


class TestRepositorio(unittest.TestCase):
    def test_nao_duplica_ao_atualizar_a_tela(self):
        with tempfile.TemporaryDirectory() as pasta:
            repo = RepositorioHistorico(Path(pasta) / "h.db")
            t = Telemetria.de_dict(exemplo())
            self.assertTrue(repo.registrar(t))    # primeira vez: entra
            self.assertFalse(repo.registrar(t))   # tela atualizou: ignorado
            self.assertEqual(len(repo.consultar("s1")), 1)

    def test_consulta_por_sessao_e_csv(self):
        with tempfile.TemporaryDirectory() as pasta:
            repo = RepositorioHistorico(Path(pasta) / "h.db")
            for ciclo in [3, 1, 2]:
                repo.registrar(Telemetria.de_dict(exemplo(ciclo, "s1")))
            repo.registrar(Telemetria.de_dict(exemplo(1, "s2")))   # planta reiniciou
            linhas = repo.consultar("s1")
            self.assertEqual([l["ciclo"] for l in linhas], [1, 2, 3])  # em ordem de ciclo
            self.assertEqual(set(repo.sessoes()), {"s1", "s2"})        # as duas sessões ficam
            csv = RepositorioHistorico.exportar_csv(linhas)
            self.assertIn("sessao,ciclo", csv.splitlines()[0])
            self.assertEqual(len(csv.splitlines()), 4)                 # cabeçalho + 3 linhas

    def test_persiste_depois_de_reabrir(self):
        with tempfile.TemporaryDirectory() as pasta:
            RepositorioHistorico(Path(pasta) / "h.db").registrar(Telemetria.de_dict(exemplo()))
            self.assertEqual(len(RepositorioHistorico(Path(pasta) / "h.db").consultar("s1")), 1)


class TestCaminhoCompleto(unittest.TestCase):
    def test_planta_controlador_leitor(self):
        """planta -> controlador C++ (--uma-vez) -> telemetria -> leitor do supervisório"""
        controlador = os.environ.get("POO_CONTROLADOR", str(Path("build/controlador").resolve()))
        with tempfile.TemporaryDirectory() as pasta:
            dados = Path(pasta)
            planta = Planta(sessao="t", seed=7)
            entrada = planta.passo(dados / "comando_planta.json")
            gravar_json(dados / "planta.json", entrada)
            r = subprocess.run([controlador, "--dados", pasta, "--uma-vez"], capture_output=True, timeout=10)
            self.assertEqual(r.returncode, 0, r.stderr)
            resultado = LeitorTelemetria(dados).ler()
            self.assertEqual(resultado.situacao, "ok")
            self.assertEqual(resultado.telemetria.ciclo, entrada["ciclo"])
            self.assertEqual(resultado.telemetria.leitura("nivel").valor, entrada["leituras"][0]["valor"])
            self.assertEqual(resultado.telemetria.comando_id, 1)


if __name__ == "__main__":
    unittest.main()
