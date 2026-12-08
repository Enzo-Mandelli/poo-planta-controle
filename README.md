# Planta, controlador e supervisório — entrega final

Projeto final de Programação Orientada a Objetos: um **controlador em C++17**
que controla uma planta simulada (um tanque com bomba e aquecedor) e um
**supervisório em Python/Streamlit** que mostra a operação, guarda o histórico
e exporta CSV. Os três processos se comunicam só por arquivos JSON.

> **Por onde começar a ler:**
> 1. este README: visão geral, como rodar, padrões, testes e limitações;
> 2. [docs/GUIA_DO_CODIGO.md](docs/GUIA_DO_CODIGO.md): **o código explicado do zero**, arquivo por arquivo, em linguagem simples;
> 3. [docs/PROJETO.md](docs/PROJETO.md): regras de controle, alarmes, falhas e o **diagrama UML**;
> 4. [docs/DEMONSTRACAO.md](docs/DEMONSTRACAO.md): roteiro da apresentação;
> 5. [AI_LOG.md](AI_LOG.md): registro do uso de IA.
>
> Contrato dos arquivos (fornecido): [docs/CONTRATO.md](docs/CONTRATO.md).
> Repositório-base do professor: `rafaelrezo/poo-planta-controle`.

---

## 1. Cenário

Usamos o tanque fornecido **sem alterar a planta**:

| Grandeza | Sensor (tag) | Unidade | Faixa | Setpoint |
|---|---|---|---|---|
| nível | `LT-01` | % | 0–100 | **60%** |
| temperatura | `TT-01` | C | 0–100 | **40 C** |

| Atuador | Faixa | Efeito por ciclo (da planta) |
|---|---|---|
| bomba | 0–100% | sobe o nível até 3 pontos; o consumo tira 1 ponto |
| aquecedor | 0–100% | sobe a temperatura até 1,5 grau; perde 4% da diferença para 20 C |

```text
              planta.json                        telemetria.json
  PLANTA  ──────────────────►  CONTROLADOR  ──────────────────►  SUPERVISÓRIO
 (Python)                         (C++)                           (Streamlit)
    ▲     comando_planta.json      │                                  │
    └──────────────────────────────┘                                  ▼
                                   ▼                             historico.db
                        controlador_estado.json                    (SQLite)
```

- **A planta simula** (fornecida pronta).
- **O controlador decide**: valida a aquisição, calcula alarmes, escolhe a atuação
  com uma das duas políticas, envia um comando numerado e publica a telemetria.
- **O supervisório apresenta**: nunca escreve na entrada da planta nem recalcula a política.

Os dois setpoints são alcançáveis: a bomba a 33,3% mantém o nível
(3 × 0,333 − 1 = 0), e com o aquecedor a 100% a temperatura de equilíbrio é 57,5 C.

## 2. Dependências

| O quê | Versão usada | Para quê |
|---|---|---|
| Linux, WSL ou equivalente, com GNU Make | — | compilar e rodar |
| g++ com C++17 | testado com g++ 15.2 | controlador (compila com `-Wall -Wextra -Werror -pedantic`) |
| Python | 3.12+ (testado com 3.14) | planta, supervisório e testes |
| [nlohmann/json](https://github.com/nlohmann/json) | **3.12.0** (MIT) | ler e gravar JSON em C++. Header único **já incluído** em `controlador/vendor/nlohmann/json.hpp`, sem instalação. `vendor/` fica fora da cobertura |
| Streamlit, pandas | `requirements.txt` | página do supervisório |
| coverage, gcovr | `requirements-dev.txt` | relatórios de cobertura |

Instalação do ambiente Python (uma vez):

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
```

## 3. Como compilar, testar e rodar

### Compilar e testar

```bash
make build                                   # compila build/controlador
make test ETAPA=03 PYTHON=.venv/bin/python   # todos os testes (fornecidos + autorais)
make cobertura ETAPA=03 PYTHON=.venv/bin/python
```

Saída esperada do teste: `Resumo: PASSOU; 7 executaveis autorais C++ e 10 casos autorais Python.`

### Rodar os três processos (três terminais, na raiz do projeto)

```bash
# 1) planta: um ciclo por segundo (Ctrl+C para parar)
make planta

# 2) controlador em modo contínuo (escolha a política)
./build/controlador --dados dados                          # histerese (padrão)
./build/controlador --dados dados --politica proporcional

# 3) supervisório: abre http://localhost:8501
make supervisor PYTHON=.venv/bin/python
```

Na página, ligue **"Atualizar a cada 2 s"** na barra lateral.

### Linha de comando do controlador

| Argumento | Efeito |
|---|---|
| `--dados DIR` | pasta dos arquivos JSON (padrão `dados`) |
| `--uma-vez` | processa uma aquisição e encerra com o código de saída |
| *(sem `--uma-vez`)* | laço contínuo: verifica `planta.json` a cada 0,5 s |
| `--politica histerese\|proporcional` | escolhe a estratégia (padrão `histerese`) |
| `--ajuda` | mostra o uso |

| Código de saída | Significado |
|---|---|
| 0 | ciclo processado, ou mesma aquisição já processada (nada a fazer) |
| 1 | argumento de linha de comando desconhecido |
| 2 | `planta.json` ausente ("aquisição indisponível") |
| 3 | JSON malformado ou fora do contrato (a mensagem diz o campo) |
| 4 | aquisição antiga (ciclo menor que o último processado na sessão) |

## 4. Parâmetros e limites do modelo

| Parâmetro | Valor | Onde |
|---|---|---|
| setpoint de nível / temperatura | 60% / 40 C | `controlador/main.cpp` |
| histerese (meia banda) | ±5% (55–65) / ±2 C (38–42) | `PoliticaLigaDesliga(60, 5, 40, 2)` |
| ganho proporcional | 10 nos dois | `PoliticaProporcional(60, 10, 40, 10)` |
| alarmes | nível < 20 (aviso), nível > 90 (crítico), temperatura > 50 (crítico) | `AvaliadorAlarmes` |
| timeout de atuação da planta | 5 ciclos sem id novo → atuadores a zero | planta (`--timeout-comando`) |
| período da planta | 1 s | planta (`--intervalo`) |
| período do controlador contínuo | 0,5 s | `main.cpp` |
| limite de obsolescência no supervisório | **10 s** | `DiagnosticoAquisicao` |
| consulta do histórico | últimas 500 aquisições da sessão | `RepositorioHistorico.consultar` |

**Limites do modelo:** a dinâmica da planta é didática e não é um modelo físico
calibrado. Os valores ficam presos entre 0 e 100, há ruído pequeno, e a planta
inicial nunca produz sensor em `falha` (o tratamento existe e é testado com dados
montados nos testes).

## 5. Diagrama UML

O diagrama de classes completo (controlador C++ e supervisório Python), com a
legenda das setas, está em [docs/PROJETO.md, seção 3](docs/PROJETO.md#3-diagrama-de-classes).
Resumo das relações principais:

- `Controlador` **compõe** uma `IPoliticaControle` (Strategy), um `AvaliadorAlarmes` e um `RepositorioEstado`;
- `PoliticaLigaDesliga` e `PoliticaProporcional` **implementam** `IPoliticaControle`;
- `Aquisicao` **compõe** 2 `Leitura` e uma `Atuacao` (observada); `Comando` compõe uma `Atuacao` (solicitada);
- `ErroArquivo` e `ErroContrato` **herdam** de `std::runtime_error`;
- no Python, `Telemetria` compõe `Leitura` e `Alarme`; `app.py` **usa** `LeitorTelemetria`, `DiagnosticoAquisicao` e `RepositorioHistorico`.

## 6. Contratos (arquivos trocados)

Formato completo em [docs/CONTRATO.md](docs/CONTRATO.md). O que o projeto acrescenta:

| Arquivo | Escritor → leitor | Observações do projeto |
|---|---|---|
| `planta.json` | planta → controlador | validado campo a campo por `Validador::deJson`; qualquer erro → código 3 e nada é gravado |
| `comando_planta.json` | controlador → planta | `{versao, sessao, id, atuadores{bomba, aquecedor}}`; no máximo **um** por aquisição nova |
| `telemetria.json` | controlador → supervisório | os 9 campos da aquisição validada + `alarmes` + **`comando_solicitado`** `{id, atuadores}` (separado da atuação observada `atuadores`) + `politica` |
| `controlador_estado.json` | controlador → controlador | `{sessao, ultimo_ciclo, ultimo_id}`; arquivo ausente ou corrompido = estado vazio |
| `historico.db` | supervisório → supervisório | SQLite, tabela `aquisicoes` com chave primária `(sessao, ciclo)` |

Toda gravação é **atômica**: escreve em `arquivo.tmp` e renomeia por cima.

Exemplo de alarme na telemetria:
`{"codigo": "NIVEL_BAIXO", "mensagem": "Nivel abaixo de 20%", "severidade": "aviso"}`

## 7. Estratégias de controle

| | Liga/desliga com histerese (`histerese`) | Proporcional (`proporcional`) |
|---|---|---|
| Regra (bomba) | < 55 → 100%; > 65 → 0%; entre 55 e 65 mantém o que a planta aplica | 10 × (60 − nível), limitado a 0–100 |
| Regra (aquecedor) | < 38 → 100%; > 42 → 0%; entre 38 e 42 mantém | 10 × (40 − temperatura), limitado a 0–100 |
| Comportamento esperado | oscila dentro da faixa (55–65 e 38–42) | sem oscilação, mas estabiliza abaixo do alvo: nível ≈ 56,7%, temperatura ≈ 35,8 C (erro em regime) |
| Memória | usa a atuação **observada** na aquisição para "manter", e por isso funciona com `--uma-vez` | nenhuma: a mesma entrada dá a mesma saída |
| Sensor em falha | desliga o atuador daquele sensor (0%) | idem |

**Entrada que diferencia as duas:** nível 58, temperatura 39, atuadores em 0 e 0.
A histerese mantém 0% e 0%; a proporcional pede bomba 20% e aquecedor 10%.
Esse caso está no teste `autorais_politicas.cpp`.

## 8. Padrões de projeto

| Padrão | Classes | Problema que resolve | Alternativa mais simples e por que não |
|---|---|---|---|
| **Strategy** | `IPoliticaControle`, `PoliticaLigaDesliga`, `PoliticaProporcional`, usadas pelo `Controlador` | trocar a lei de controle sem alterar o `Controlador` (`--politica`) | `if/switch` no `Controlador`: cada política nova mexeria no orquestrador, e a política não poderia ser testada isolada |
| **Command** | `Comando` (sessão + id + `Atuacao`) | dar identidade ao pedido para saber se a planta aplicou **aquele** pedido (`confirmadoPor`: `ultimo_comando >= id`) | gravar só os dois números: perde-se o rastreio entre pedido e confirmação |
| **Repository** | `RepositorioEstado` (C++, JSON) e `RepositorioHistorico` (Python, SQLite) | isolar o armazenamento; o `Controlador` e a tela não sabem de arquivo nem de SQL | `sqlite3` direto no `app.py`: não dá para testar sem abrir o Streamlit |

Princípios de OO aplicados: **encapsulamento** com validação no construtor
(`Atuacao`, `Leitura` e `Aquisicao` nunca existem inválidas), **herança** nos erros
(`ErroArquivo`, `ErroContrato`), **polimorfismo** (`politica->decidir(aq)`) e
**composição** (`Aquisicao` tem `Leitura` e `Atuacao`; `Controlador` tem política, avaliador e repositório).

## 9. Matriz de testes

Testes autorais: `tests/cpp/autorais_*.cpp` (7 executáveis) e
`tests/autorais_supervisor.py` (10 casos). Testes fornecidos: `tests/test_*.py`.
Tipo de caso: **C** = comum, **F** = fronteira, **X** = falha/entrada inválida.

| Objeto / método | Comportamento verificado | Teste | Tipo | Lacuna conhecida |
|---|---|---|---|---|
| `Atuacao` (construtor, getters) | guarda 40/90; aceita 0 e 100; recusa 101, −90 e NaN | `autorais_atuacao` | C, F, X | infinito não testado separadamente (mesma linha do NaN) |
| `Leitura` (construtor, `operando`) | operando guarda tudo; falha sem valor é aceita; 0 e 100 aceitos; recusa operando sem valor, falha com valor, status desconhecido, 100,5, −0,1, NaN e tag vazia | `autorais_leitura` | C, F, X | — |
| `Aquisicao` (construtor, `nivel`, `temperatura`) | guarda os campos; sensor em falha → `nivel()` vazio e temperatura disponível; ciclo 1 e ultimo_comando 0 aceitos; recusa versão 2, sessão vazia, ciclo 0 e ultimo_comando −1 | `autorais_aquisicao` | C, F, X | caso "tipo inexistente na lista" (linha 36 do `.cpp`) não exercitado; o validador já impede |
| `Validador::deJson` | exemplo do contrato vira `Aquisicao`; falha com `null` aceita; recusa 17 documentos inválidos (não objeto, versão booleana/2, ciclo texto/0, sessão vazia, timestamp fora do formato, ultimo_comando −1, motivo desconhecido, unidade F, nível 100,5, sem temperatura, atuador extra, bomba texto, campo ausente) | `autorais_validador` + `test_controlador` (fornecido) | C, F, X | valor de leitura como texto e tipo desconhecido não testados (linhas 69 e 79 descobertas) |
| `GerenciadorJson::ler` / `gravarAtomico` | arquivo ausente → código 2; JSON malformado → código 3; gravação via `.tmp` + rename | `test_controlador` (fornecido), `autorais_comando` (caso 6/7), `autorais_supervisor` (caminho completo) | C, X | falha de **gravação** (disco cheio/sem permissão) não testada |
| `RegraLimite` / `AvaliadorAlarmes::avaliar` | 60/40 sem alarme; 20,0 não dispara e 19,9 dispara; 90,0/90,1; 50,0/50,1; sensor em falha → `SENSOR_FALHA` e não `NIVEL_BAIXO`; `MODO_SEGURO`; `COMANDO_REJEITADO` | `autorais_alarmes` | C, F, X | — |
| `Telemetria::montar` | sensor em falha vira `null`; leva todos os alarmes; `motivo_seguro` nulo vira `null`; formato aceito pelo supervisório | `autorais_alarmes`, `test_controlador`, `test_supervisor` (fornecidos) | C, X | — |
| `PoliticaLigaDesliga::decidir` | 54,9 liga e 65,1 desliga a bomba; 37,9/42,1 no aquecedor; dentro da banda (55,0 e 65,0) mantém ligado ou desligado conforme a planta; sensor em falha → 0 | `autorais_politicas` | C, F, X | — |
| `PoliticaProporcional::decidir` | 58/39 → 20/10; satura em 100 (nível 40) e em 0 (nível 70); erro zero no setpoint; sensor em falha → 0 | `autorais_politicas` | C, F, X | — |
| `IPoliticaControle` (polimorfismo) | as duas usadas por ponteiro para a interface; `nome()` correto | `autorais_politicas` | C | — |
| `Comando::paraJson` / `confirmadoPor` | JSON no formato do contrato; `ultimo_comando` 3 não confirma o id 4, 4 confirma, 5 também; outra sessão nunca confirma | `autorais_comando` | C, F, X | — |
| `EstadoControlador` (`jaProcessou`, `ehAntiga`, `proximoId`, `reiniciar`) | ciclo repetido detectado; ciclo 4 depois do 5 é antigo; próximo id = max(emitido, confirmado) + 1; sessão nova zera e recomeça no id 1 | `autorais_comando` | C, F, X | — |
| `RepositorioEstado` (`carregar`, `salvar`) | arquivo corrompido → estado vazio sem exceção; salvar e carregar devolve o mesmo estado | `autorais_comando` | C, X | — |
| `Controlador::executarCiclo` | gera telemetria e comando; mesmo ciclo não gera novo comando; comando aplicado pela planta no ciclo seguinte; ausente → 2; inválido → 3 | `test_controlador` (fornecido), `autorais_supervisor` (caminho completo) | C, X | **código 4 (aquisição antiga) sem teste automático** (linhas 37–38 descobertas); conferido à mão |
| `main` (CLI) | `--dados`, `--uma-vez` e política padrão | testes de integração | C | `--politica`, `--ajuda`, argumento desconhecido (código 1) e laço contínuo sem teste automático (55% das linhas) |
| `Telemetria.de_dict` (Python) | converte a telemetria válida (ciclo, valores, unidade, timestamp UTC); sensor em falha → `valor` None; recusa ciclo booleano, ciclo texto, ciclo 0, sessão vazia, timestamp fora do formato, lista e dicionário vazio | `autorais_supervisor` (`TestDominio`) | C, F, X | valor não finito (linha 74) não testado |
| `Telemetria.comando_confirmado` | pediu 4 e a planta aceitou 3 → falso; aceitou 4 → verdadeiro | `autorais_supervisor` | C, F | sem `comando_solicitado` (linha 52) não testado |
| `LeitorTelemetria.ler` | ausente, inválido e ok | `autorais_supervisor` (`TestLeitor`) | C, X | — |
| `DiagnosticoAquisicao.avaliar` | 10,0 s atual; 10,1 s obsoleta; idade de 3 s calculada | `autorais_supervisor` (`TestDiagnostico`) | C, F | — |
| `RepositorioHistorico` | não duplica o mesmo (sessão, ciclo); consulta em ordem de ciclo; duas sessões; CSV com cabeçalho + 3 linhas; persiste depois de reabrir | `autorais_supervisor` (`TestRepositorio`) | C, F, X | CSV de lista vazia (linha 72) não testado |
| `app.py` (tela) | tabela com LT-01/63.25; aviso para ausente e erro para JSON inválido | `test_supervisor` (fornecido, AppTest) | C, X | alarmes, aquisição obsoleta e comando "aguardando" não verificados automaticamente; conferidos na demonstração |
| integração planta → controlador → leitor | um ciclo real da planta, o controlador C++ com `--uma-vez` e o leitor Python; comando id 1 | `autorais_supervisor` (`TestCaminhoCompleto`) | C | — |

**Prova de que os testes detectam erros:** durante o desenvolvimento, o teste
de fronteira da histerese (nível 65,0 deve manter a bomba) **falhou** e revelou
um erro real (`> setpoint` em vez de `> setpoint + banda`). O mesmo aconteceu com
`confirmadoPor` usando `==` em vez de `>=`. Detalhes no [AI_LOG](AI_LOG.md).

## 10. Cobertura

```bash
make cobertura ETAPA=03 PYTHON=.venv/bin/python
```

Relatórios: `build/relatorios/cpp/index.html` e `build/relatorios/python/index.html`
(a CI também os publica como artefato `cobertura`).

| Código | Linhas | Ramos | Observação |
|---|---|---|---|
| Controlador C++ (sem `vendor/`) | **93,9%** (416/443) | 54,6% | `main.cpp` 55%; o resto ≥ 88% |
| `supervisor/diagnostico.py`, `leitor.py` | 100% | 100% | |
| `supervisor/repositorio.py` | 95% | | falta CSV vazio |
| `supervisor/dominio.py` | 90% | | faltam ramos de valor não finito e telemetria sem comando |
| `supervisor/app.py` | 80% | | faltam os ramos de alarmes, obsoleta e auto-atualização |
| `planta/simulador.py` (fornecido) | 95% | | não é código da equipe |

**Análise:**
- O percentual de **ramos** do C++ é baixo principalmente porque o g++ cria ramos
  invisíveis de tratamento de exceção em quase toda chamada (por exemplo, em cada
  `std::string` temporária). Esses ramos não são caminhos de regra do projeto.
  Para investigar, abra `Controlador.cpp` no relatório HTML e compare os ramos
  marcados com os `if` reais.
- As lacunas **reais** estão na matriz acima: o código 4 (aquisição antiga), os
  argumentos do `main` e os ramos visuais da tela. Para fechar o código 4, o
  teste seria: rodar o controlador com ciclo 5, regravar o `planta.json` com
  ciclo 3 na mesma sessão e esperar o código 4.
- Linha executada não prova resultado correto. Por isso todos os testes autorais
  conferem **valores esperados**, e não só que o código rodou.

## 11. Persistência

- **Estado do controlador** (`controlador_estado.json`): guarda o último par
  sessão/ciclo processado e o último id emitido, inclusive entre execuções `--uma-vez`.
  Com isso o controlador nunca processa a mesma aquisição duas vezes nem repete um id.
- **Histórico** (`dados/historico.db`, SQLite): uma linha por aquisição, com chave
  `(sessao, ciclo)`; `INSERT OR IGNORE` evita duplicatas quando a página atualiza.
  A tela consulta por sessão, desenha nível e temperatura e exporta CSV.
  Só aquisições **atuais** (não obsoletas) entram no histórico.

## 12. Obsolescência e recuperação

| Situação | O que acontece | Como se recupera |
|---|---|---|
| controlador parou | a planta zera os atuadores após 5 ciclos (`MODO_SEGURO` / `comando_expirado`); depois de 10 s a tela mostra **"Aquisição obsoleta"** e para de gravar histórico | reiniciar o controlador: ele lê o estado salvo e usa `max(último emitido, último confirmado) + 1` como próximo id |
| planta reiniciou | sessão nova | o controlador descarta o estado da sessão anterior e recomeça os ids; o histórico ganha uma sessão nova |
| `controlador_estado.json` apagado ou corrompido | tratado como vazio | automático (id calculado pelo `ultimo_comando` da planta) |
| `planta.json` inválido ou ausente | código 3 ou 2, sem gravar nada | a telemetria válida anterior permanece; o próximo ciclo válido retoma |
| `telemetria.json` inválido ou ausente | a tela mostra erro ou aviso, sem quebrar | automático quando o controlador voltar a publicar |
| mesma aquisição lida de novo | ignorada (não reenvia comando, para não renovar o timeout da planta) | — |

O limite de 10 s é **diferente** do timeout de 5 ciclos da planta, como o contrato
exige: um é o prazo da planta para entrar em modo seguro, o outro é o prazo da
tela para avisar o operador.

## 13. Divisão do trabalho

**Trabalho individual** (Enzo Mandelli): cenário, controlador C++, supervisório,
testes e documentação. Não houve revisão cruzada entre membros. As PRs registram
"não se aplica (trabalho individual)". O uso de IA está registrado em [AI_LOG.md](AI_LOG.md).

| Etapa | Branch | PR | Conteúdo |
|---|---|---|---|
| 00 | `projeto/00-ambiente` | #1 | cenário, regras, UML inicial |
| 01 | `projeto/01-aquisicao` | #2 | domínio, validação, JSON, alarmes, telemetria |
| 02 | `projeto/02-controle` | #3 | políticas (Strategy), comando (Command), estado (Repository) |
| 03 | `projeto/03-supervisor` | #4 | supervisório, SQLite, gráficos, CSV |
| 04 | `projeto/04-entrega` | #5 | documentação final, matriz de testes, cobertura, teste de alarmes |

## 14. Limitações conhecidas

- **Snapshots perdem ciclos:** se a tela atualizar mais devagar que a planta, alguns
  ciclos não entram no histórico. O sistema não promete aquisição sem perdas.
- **Proporcional com erro em regime:** estabiliza em ≈ 56,7% e ≈ 35,8 C, abaixo dos
  setpoints. Resolveria com um termo integral (PI), fora do escopo.
- **Histerese oscila** entre 55–65% e 38–42 C, por definição.
- **Parâmetros fixos no código** (`main.cpp`); mudar setpoints exige recompilar.
- **Sem testes automáticos** para o código 4, os argumentos do `main` e os ramos visuais da tela (ver matriz).
- **Gravação atômica** vale para um arquivo; não há transação entre `comando_planta.json`
  e `telemetria.json` nem garantia diante de queda de energia.
- O supervisório não envia comandos de operador (extensão opcional não implementada).
- A planta inicial nunca gera sensor em `falha`; esse caminho só é exercitado nos testes.
