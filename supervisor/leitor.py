"""Lê telemetria.json e diz o que aconteceu: ok, ausente ou invalido."""

from dataclasses import dataclass
import json
from pathlib import Path

from supervisor.dominio import ErroTelemetria, Telemetria


@dataclass(frozen=True)
class ResultadoLeitura:
    situacao: str                  # "ok", "ausente" ou "invalido"
    telemetria: Telemetria | None  # só preenchida quando situacao == "ok"
    mensagem: str


class LeitorTelemetria:
    def __init__(self, diretorio):
        self.diretorio = Path(diretorio)

    def ler(self):
        caminho = self.diretorio / "telemetria.json"
        try:
            texto = caminho.read_text(encoding="utf-8")
        except FileNotFoundError:
            return ResultadoLeitura("ausente", None, "aquisicao indisponivel: telemetria.json nao existe")
        try:
            telemetria = Telemetria.de_dict(json.loads(texto))
        except (json.JSONDecodeError, ErroTelemetria) as erro:
            return ResultadoLeitura("invalido", None, f"telemetria invalida: {erro}")
        return ResultadoLeitura("ok", telemetria, "")
