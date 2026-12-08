"""Diz se a aquisição está atual ou obsoleta (velha demais)."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Situacao:
    estado: str    # "atual" ou "obsoleta"
    idade_s: float # quantos segundos se passaram desde a aquisição


class DiagnosticoAquisicao:
    # 10 s: a planta publica a cada 1 s, então são ~10 ciclos perdidos.
    # É diferente do timeout de atuação da planta (5 ciclos), como o contrato exige.
    def __init__(self, limite_s=10.0):
        self.limite_s = limite_s

    def avaliar(self, telemetria, agora):
        # "agora" vem de fora (e não de datetime.now() aqui dentro) para o teste não depender do relógio
        idade = (agora - telemetria.timestamp).total_seconds()
        # fronteira: exatamente 10,0 s ainda é atual; 10,1 s já é obsoleta
        if idade > self.limite_s:
            return Situacao("obsoleta", idade)
        return Situacao("atual", idade)
