"""Objetos do supervisório: a telemetria do controlador virada objeto Python, já validada."""

from dataclasses import dataclass
from datetime import datetime, timezone
import math


class ErroTelemetria(ValueError):
    """telemetria.json fora do formato esperado"""


@dataclass(frozen=True)  # frozen = imutável, igual aos getters const do C++
class Leitura:
    tag: str
    tipo: str
    valor: float | None  # None quando o sensor está em falha (null no json)
    unidade: str
    status: str


@dataclass(frozen=True)
class Alarme:
    codigo: str
    mensagem: str
    severidade: str


@dataclass(frozen=True)
class Telemetria:
    sessao: str
    ciclo: int
    timestamp: datetime
    leituras: list
    atuadores: dict           # atuação OBSERVADA (o que a planta aplicou)
    ultimo_comando: int       # último id que a planta confirmou
    erro_comando: str | None
    motivo_seguro: str | None
    alarmes: list
    comando_id: int | None    # id do comando SOLICITADO pelo controlador (pode não existir)
    politica: str | None

    def leitura(self, tipo):
        """devolve a Leitura do tipo pedido ("nivel" ou "temperatura"), ou None"""
        for l in self.leituras:
            if l.tipo == tipo:
                return l
        return None

    def comando_confirmado(self):
        """o comando que o controlador pediu já foi aceito pela planta?"""
        if self.comando_id is None:
            return False
        return self.ultimo_comando >= self.comando_id

    @staticmethod
    def de_dict(d):
        """converte o dicionário do json em Telemetria; lança ErroTelemetria se algo estiver errado"""
        if not isinstance(d, dict):
            raise ErroTelemetria("telemetria deve ser um objeto JSON")
        try:
            sessao = d["sessao"]
            ciclo = d["ciclo"]
            if not isinstance(sessao, str) or not sessao:
                raise ErroTelemetria("sessao deve ser texto nao vazio")
            # type(...) is int recusa True/False (em Python, bool é subclasse de int)
            if type(ciclo) is not int or ciclo <= 0:
                raise ErroTelemetria("ciclo deve ser inteiro positivo")
            timestamp = datetime.strptime(d["timestamp"], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)

            leituras = []
            for l in d["leituras"]:
                valor = l["valor"]
                if valor is not None and (type(valor) not in (int, float) or not math.isfinite(valor)):
                    raise ErroTelemetria(f"valor invalido em {l.get('tag')}")
                leituras.append(Leitura(l["tag"], l["tipo"], valor, l["unidade"], l["status"]))

            alarmes = [Alarme(a["codigo"], a["mensagem"], a["severidade"]) for a in d["alarmes"]]

            comando = d.get("comando_solicitado")  # só existe a partir da etapa 02
            comando_id = comando["id"] if isinstance(comando, dict) else None

            return Telemetria(sessao, ciclo, timestamp, leituras, dict(d["atuadores"]),
                              d["ultimo_comando"], d.get("erro_comando"), d.get("motivo_seguro"),
                              alarmes, comando_id, d.get("politica"))
        except (KeyError, TypeError, ValueError) as erro:
            if isinstance(erro, ErroTelemetria):
                raise
            raise ErroTelemetria(f"campo ausente ou invalido: {erro}") from erro
