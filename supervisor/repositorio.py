"""REPOSITORY: histórico em SQLite, sem a tela saber nada de SQL."""

import csv
import io
import json
import sqlite3
from pathlib import Path


class RepositorioHistorico:
    def __init__(self, caminho):
        self.caminho = Path(caminho)
        self.caminho.parent.mkdir(parents=True, exist_ok=True)
        with self._conectar() as banco:
            # a chave primária (sessao, ciclo) é a identidade da aquisição:
            # o banco recusa a mesma aquisição duas vezes
            banco.execute("""
                CREATE TABLE IF NOT EXISTS aquisicoes (
                    sessao TEXT NOT NULL,
                    ciclo INTEGER NOT NULL,
                    timestamp TEXT NOT NULL,
                    nivel REAL,
                    temperatura REAL,
                    bomba REAL,
                    aquecedor REAL,
                    ultimo_comando INTEGER,
                    comando_id INTEGER,
                    alarmes TEXT,
                    PRIMARY KEY (sessao, ciclo)
                )""")

    def _conectar(self):
        return sqlite3.connect(self.caminho)

    def registrar(self, t):
        """grava a telemetria; devolve True se era nova, False se o ciclo já estava no banco"""
        nivel = t.leitura("nivel")
        temperatura = t.leitura("temperatura")
        with self._conectar() as banco:
            # INSERT OR IGNORE: se (sessao, ciclo) já existe, o SQLite ignora sem erro
            cursor = banco.execute(
                "INSERT OR IGNORE INTO aquisicoes VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
                (t.sessao, t.ciclo, t.timestamp.isoformat(),
                 nivel.valor if nivel else None,
                 temperatura.valor if temperatura else None,
                 t.atuadores.get("bomba"), t.atuadores.get("aquecedor"),
                 t.ultimo_comando, t.comando_id,
                 json.dumps([a.codigo for a in t.alarmes])))
            # rowcount = quantas linhas entraram: 1 se era nova, 0 se foi ignorada
            return cursor.rowcount == 1

    def consultar(self, sessao, limite=500):
        """últimas aquisições da sessão, em ordem de ciclo"""
        with self._conectar() as banco:
            banco.row_factory = sqlite3.Row
            linhas = banco.execute(
                "SELECT * FROM (SELECT * FROM aquisicoes WHERE sessao = ? ORDER BY ciclo DESC LIMIT ?)"
                " ORDER BY ciclo", (sessao, limite)).fetchall()
            return [dict(l) for l in linhas]

    def sessoes(self):
        """sessões gravadas, da mais recente para a mais antiga"""
        with self._conectar() as banco:
            linhas = banco.execute(
                "SELECT sessao FROM aquisicoes GROUP BY sessao ORDER BY MAX(timestamp) DESC").fetchall()
            return [l[0] for l in linhas]

    @staticmethod
    def exportar_csv(linhas):
        """transforma as linhas consultadas em texto CSV (para o botão de download)"""
        if not linhas:
            return ""
        saida = io.StringIO()
        escritor = csv.DictWriter(saida, fieldnames=list(linhas[0].keys()))
        escritor.writeheader()
        escritor.writerows(linhas)
        return saida.getvalue()
