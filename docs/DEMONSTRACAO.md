# Roteiro da demonstração (10–12 minutos)

Roteiro passo a passo para a apresentação. Cada bloco diz **o que fazer**,
**o que mostrar** e **o que falar**. Ensaie uma vez antes, com o cronômetro.

## Antes de começar (fora do tempo)

```bash
cd poo-planta-controle
git switch main && git pull
make build
rm -f dados/*.json dados/historico.db    # começar com a pasta limpa
```

Deixe abertos: **três terminais** na raiz do projeto, o navegador, o VS Code
com `controlador/Controlador.cpp` e `controlador/Politicas.hpp`, e este roteiro.

---

## 1. Visão geral (1 min)

**Mostrar:** o desenho do README (seção 1).

**Falar:** "São três processos que só conversam por arquivos JSON. A planta
simula o tanque, o controlador em C++ decide, e o supervisório em Streamlit só
mostra e guarda o histórico. Cada arquivo tem um único escritor."

## 2. Subir o sistema (2 min)

```bash
# terminal 1
make planta
# terminal 2
./build/controlador --dados dados
# terminal 3
make supervisor PYTHON=.venv/bin/python
```

**Mostrar no navegador:** ligar "Atualizar a cada 2 s". Apontar:
- sessão e ciclo subindo, idade da aquisição (< 2 s), política "histerese";
- tabela de leituras com unidade;
- **bomba/aquecedor aplicados** × **Comando #N confirmado**;
- no início, o alarme `MODO_SEGURO` (a planta começa sem comando) sumindo.

**Falar:** "Observada é o que a planta aplica; solicitada é o que eu pedi.
O pedido só conta como confirmado quando a planta devolve o id em `ultimo_comando`."

## 3. As duas políticas: Strategy (2 min)

**Mostrar no código:** `Politicas.hpp` (a interface com `= 0`) e, em
`Controlador.cpp`, a linha `politica->decidir(aq)`.

**Falar:** "O Controlador só conhece a interface. Trocar a política é um argumento."

**Fazer:** no terminal 2, Ctrl+C e:

```bash
./build/controlador --dados dados --politica proporcional
```

**Mostrar:** no gráfico do nível, a histerese **oscilava entre 55 e 65**; a
proporcional **estabiliza perto de 56,7%**, abaixo dos 60 (erro em regime do
controle só proporcional). Mostrar que a política na tela mudou para "proporcional".

## 4. Falhas e recuperação (3 min)

**a) Controlador parado:** Ctrl+C no terminal 2 e espere.
- Depois de ~5 s, a planta zera os atuadores → alarme `MODO_SEGURO` (comando_expirado).
- Depois de 10 s, a tela mostra **"Aquisição obsoleta"** e para de gravar histórico.
- **Falar:** "São dois prazos diferentes: 5 ciclos da planta para desligar e 10 s da tela para avisar."
- Religue o controlador: ele continua com o próximo id (estado salvo em `controlador_estado.json`).

**b) Entrada inválida** (num quarto terminal; usa uma pasta separada, `/tmp/demo`, para não mexer na demonstração):

```bash
mkdir -p /tmp/demo && echo '{"versao": 1' > /tmp/demo/planta.json
./build/controlador --dados /tmp/demo --uma-vez; echo "codigo: $?"     # código 3
rm /tmp/demo/planta.json
./build/controlador --dados /tmp/demo --uma-vez; echo "codigo: $?"     # código 2
./build/controlador --opcao-errada; echo "codigo: $?"                  # código 1
```

**Falar:** "JSON quebrado dá código 3 e não sobrescreve a telemetria; arquivo
ausente dá 2; argumento errado dá 1."

**c) Histórico sem duplicar:** atualize a página várias vezes e mostre que a
contagem "N aquisições registradas" só cresce com ciclos novos. Explique a chave
`(sessao, ciclo)` + `INSERT OR IGNORE`. Clique em **Exportar CSV**.

## 5. Testes e cobertura (2 min)

```bash
make test ETAPA=03 PYTHON=.venv/bin/python
```

**Mostrar:** as linhas `AUTORAL C++: ... OK` e o resumo
`PASSOU; 7 executaveis autorais C++ e 10 casos autorais Python`.

**Mostrar um teste de fronteira:** `tests/cpp/autorais_alarmes.cpp`
(20,0 não dispara, 19,9 dispara) ou `autorais_politicas.cpp` (65,0 mantém a bomba).

**Contar:** "O teste do 65,0 falhou durante o desenvolvimento e mostrou que eu
tinha escrito `> setpoint` em vez de `> setpoint + banda`."

**Cobertura:** abrir `build/relatorios/cpp/index.html` e mostrar uma **lacuna**:
`Controlador.cpp`, linhas do código 4 (aquisição antiga) em vermelho. Explicar
como testar (ciclo 5, depois ciclo 3 na mesma sessão → código 4) e que linha
executada não prova resultado certo.

## 6. Fechamento (1 min)

- Padrões: Strategy (políticas), Command (comando com id), Repository (estado e histórico).
- Limitações: snapshots podem perder ciclos; a proporcional tem erro em regime; parâmetros fixos no código.
- Uso de IA registrado no `AI_LOG.md`.

---

## Se algo der errado na hora

| Problema | Solução rápida |
|---|---|
| tela "telemetria.json não existe" | o controlador não está rodando, ou a pasta é outra |
| tudo zerado com `MODO_SEGURO` | o controlador parou; religue |
| `streamlit: command not found` | use `PYTHON=.venv/bin/python` |
| erro de compilação | `rm -rf build && make build` |
| porta 8501 ocupada | feche o Streamlit antigo (Ctrl+C) |
