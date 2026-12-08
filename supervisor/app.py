"""Tela do supervisório: só apresenta. Lê, diagnostica, registra, consulta e desenha.
Nenhuma regra de controle aqui; a tela nunca escreve na entrada da planta."""

from datetime import datetime, timezone
import os
from pathlib import Path
import sys
import time

import pandas as pd
import streamlit as st

# o streamlit roda este arquivo direto; isso deixa "import supervisor.x" funcionar
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from supervisor.diagnostico import DiagnosticoAquisicao  # noqa: E402
from supervisor.leitor import LeitorTelemetria  # noqa: E402
from supervisor.repositorio import RepositorioHistorico  # noqa: E402


def mostrar_atual(t, situacao):
    """a aquisição mais recente: leituras, atuação, comando e alarmes"""
    st.subheader(f"Sessão {t.sessao} · ciclo {t.ciclo}")
    if situacao.estado == "obsoleta":
        st.warning(f"Aquisição obsoleta há {situacao.idade_s:.0f} s (limite 10 s): o controlador ou a planta parou?")
    else:
        st.caption(f"Idade da aquisição: {situacao.idade_s:.1f} s · {t.timestamp:%Y-%m-%d %H:%M:%S} UTC"
                   + (f" · política: {t.politica}" if t.politica else ""))

    # leituras com unidade (o teste de contrato procura esta tabela)
    st.markdown("**Leituras**")
    st.dataframe(pd.DataFrame([
        {"tag": l.tag, "tipo": l.tipo, "valor": l.valor, "unidade": l.unidade, "status": l.status}
        for l in t.leituras]), hide_index=True)

    # atuação observada × comando solicitado
    col1, col2, col3 = st.columns(3)
    col1.metric("Bomba aplicada", f"{t.atuadores.get('bomba', 0):.1f} %")
    col2.metric("Aquecedor aplicado", f"{t.atuadores.get('aquecedor', 0):.1f} %")
    if t.comando_id is None:
        col3.metric("Comando", "nenhum", help="o controlador ainda não pediu atuação")
    else:
        estado = "confirmado" if t.comando_confirmado() else "aguardando a planta"
        col3.metric(f"Comando #{t.comando_id}", estado, help=f"último id aceito pela planta: {t.ultimo_comando}")

    # alarmes
    if t.alarmes:
        for a in t.alarmes:
            if a.severidade == "critico":
                st.error(f"🔴 {a.codigo}: {a.mensagem}")
            else:
                st.warning(f"🟡 {a.codigo}: {a.mensagem}")
    else:
        st.success("Sem alarmes ativos")


def mostrar_historico(repositorio, sessao_atual):
    """histórico do SQLite: gráficos das duas grandezas e exportação CSV"""
    st.divider()
    st.subheader("Histórico")
    sessoes = repositorio.sessoes()
    if not sessoes:
        st.info("Histórico vazio.")
        return
    indice = sessoes.index(sessao_atual) if sessao_atual in sessoes else 0
    sessao = st.selectbox("Sessão", sessoes, index=indice)
    linhas = repositorio.consultar(sessao)
    tabela = pd.DataFrame(linhas).set_index("ciclo")

    col1, col2 = st.columns(2)
    col1.markdown("**Nível (%)**")
    col1.line_chart(tabela["nivel"])
    col2.markdown("**Temperatura (C)**")
    col2.line_chart(tabela["temperatura"])

    st.download_button("Exportar CSV", RepositorioHistorico.exportar_csv(linhas),
                       file_name=f"historico_{sessao}.csv", mime="text/csv")
    st.caption(f"{len(linhas)} aquisições registradas nesta sessão. "
               "Snapshots podem perder ciclos se a tela atualizar mais devagar que a planta.")


def main():
    dados = Path(os.environ.get("POO_DADOS", "dados"))
    st.title("Supervisório da planta didática")
    st.caption(f"Diretório de integração: {dados}")

    repositorio = RepositorioHistorico(dados / "historico.db")
    resultado = LeitorTelemetria(dados).ler()

    sessao_atual = None
    if resultado.situacao == "ausente":
        st.warning(resultado.mensagem)
    elif resultado.situacao == "invalido":
        st.error(resultado.mensagem)
    else:
        t = resultado.telemetria
        sessao_atual = t.sessao
        situacao = DiagnosticoAquisicao().avaliar(t, datetime.now(timezone.utc))
        if situacao.estado == "atual":
            repositorio.registrar(t)  # repetido não duplica (chave sessao/ciclo)
        mostrar_atual(t, situacao)

    mostrar_historico(repositorio, sessao_atual)

    # atualização automática opcional (desligada por padrão para os testes)
    if st.sidebar.toggle("Atualizar a cada 2 s", value=False):
        time.sleep(2)
        st.rerun()


main()
