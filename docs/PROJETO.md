# Projeto: cenário, regras e UML (versão final)

Este documento descreve o cenário, as regras de controle, os alarmes, o tratamento
de falhas e o diagrama de classes **como implementados**. O rascunho da etapa 00
foi revisado na etapa 04 (ver "Mudanças em relação ao rascunho" na seção 3).
Para a explicação do código em linguagem simples, veja [GUIA_DO_CODIGO.md](GUIA_DO_CODIGO.md).

## 1. Cenário

O projeto usa o tanque fornecido sem adaptar a planta: duas grandezas (nível em %,
temperatura em C) e dois atuadores (bomba e aquecedor, de 0 a 100%). O controlador
é escrito em C++17 e o supervisório em Python/Streamlit. Os três processos rodam
separados e só se comunicam por arquivos JSON em `dados/`.

| Arquivo | Escritor | Leitor | Conteúdo |
| --- | --- | --- | --- |
| `planta.json` | planta (fornecida) | controlador | aquisição do ciclo e confirmação do último comando aceito |
| `comando_planta.json` | controlador | planta | próxima atuação: sessão, id e os dois percentuais |
| `telemetria.json` | controlador | supervisório | aquisição validada + lista de alarmes |
| `controlador_estado.json` | controlador | controlador | último par sessão/ciclo processado e último id emitido |

A planta simula, o controlador decide e o supervisório apresenta. O supervisório
nunca escreve na entrada da planta nem recalcula a política. A CLI do controlador
é `controlador --dados DIR --uma-vez`.

## 2. Regras de negócio e parâmetros

Os setpoints são **nível 60%** e **temperatura 40 C**. Pela dinâmica de
`planta/simulador.py`, o nível se estabiliza com a bomba em 33,3%
(3 × 0,333 − 1 = 0). Com o aquecedor em 100%, a temperatura de equilíbrio é
57,5 C (1,5 = 0,04 × (T − 20)). Os dois setpoints são, portanto, alcançáveis.

### Política 1: liga/desliga com histerese (`PoliticaLigaDesliga`)

- Bomba: 100% se nível < 55; 0% se nível > 65; entre 55 e 65, mantém a última decisão.
- Aquecedor: 100% se temperatura < 38; 0% se temperatura > 42; entre 38 e 42, mantém a última decisão.
- "Manter" significa repetir o que a planta informa em `atuadores` (valor > 0 → 100,
  senão 0). Assim a política funciona com `--uma-vez`, em que cada execução é um
  processo novo e nada fica na memória.
- Esperado: o nível oscila entre cerca de 55 e 65, e a temperatura entre 38 e 42.

### Política 2: proporcional (`PoliticaProporcional`)

- Bomba = saturar(10 × (60 − nível), 0, 100).
- Aquecedor = saturar(10 × (40 − temperatura), 0, 100).
- Não guarda estado: a mesma entrada sempre dá a mesma saída.
- Esperado: sem oscilação, mas com erro em regime. O nível estabiliza perto de
  56,7% e a temperatura perto de 35,8 C, desvio típico do controle só proporcional.

Entrada que diferencia as duas: nível 58 e temperatura 39, com `atuadores` em 0 e 0.
A liga/desliga mantém 0% e 0%; a proporcional pede bomba 20% e aquecedor 10%.

### Alarmes (calculados pelo controlador e gravados na telemetria)

| Código | Regra | Fronteira | Severidade |
| --- | --- | --- | --- |
| NIVEL_BAIXO | nível < 20 % | 20,0 não dispara; 19,999 dispara | aviso |
| NIVEL_ALTO | nível > 90 % | 90,0 não dispara; 90,001 dispara | critico |
| TEMPERATURA_ALTA | temperatura > 50 C | 50,0 não dispara; 50,001 dispara | critico |
| SENSOR_FALHA | alguma leitura com `status` falha | qualquer leitura em falha | critico |
| MODO_SEGURO | `motivo_seguro` diferente de null | qualquer motivo | aviso |
| COMANDO_REJEITADO | `erro_comando` diferente de null | qualquer texto | aviso |

### Prazos (diferentes entre si, como o contrato exige)

- Timeout de atuação da planta: 5 ciclos sem id novo (padrão de `--timeout-comando`).
- Obsolescência no supervisório: aquisição com mais de 10 s é marcada como obsoleta.
  A planta publica a cada 1 s, então 10 s equivalem a cerca de 10 ciclos perdidos.
- Laço contínuo do controlador (sem `--uma-vez`): verifica `planta.json` a cada 0,5 s.

### Tratamento de falhas no controlador

Nenhuma falha vira medição nova, e o controlador nunca sobrescreve `telemetria.json`
com dados que não validou.

| Situação | Comportamento | Código de saída |
| --- | --- | --- |
| `planta.json` ausente | stderr "aquisição indisponível"; não grava nada | 2 |
| JSON malformado ou campo com tipo/unidade errados | stderr com o motivo ou o campo; não grava nada | 3 |
| Mesmo par sessão/ciclo já processado | não emite comando nem renova o anterior | 0 |
| Ciclo menor que o último processado na mesma sessão | stderr "aquisição antiga"; não grava nada | 4 |
| Sessão nova (planta reiniciou) | descarta o estado anterior; próximo id = `ultimo_comando` + 1 | 0 |
| Controlador reiniciado no meio da sessão | próximo id = max(último emitido, `ultimo_comando`) + 1 | 0 |
| `controlador_estado.json` corrompido | trata como vazio; próximo id = `ultimo_comando` + 1 | 0 |
| Argumento de CLI desconhecido | imprime o uso | 1 |

A confirmação só conta quando a planta devolve o id em `ultimo_comando` e os mesmos
percentuais em `atuadores`. Gravar `comando_planta.json` não prova que o comando foi aplicado.

## 3. Diagrama de classes

O controlador gira em torno de `Controlador`, que compõe a política (Strategy),
o avaliador de alarmes e o repositório de estado. O supervisório separa leitura,
diagnóstico e histórico da tela.

### Controlador (C++)

```mermaid
classDiagram
    direction TB
    class IPoliticaControle {
        <<interface>>
        +decidir(Aquisicao aq) Atuacao*
        +nome() string*
    }
    class PoliticaLigaDesliga {
        -double setpointNivel
        -double bandaNivel
        -double setpointTemp
        -double bandaTemp
        +decidir(Aquisicao aq) Atuacao
        +nome() string
    }
    class PoliticaProporcional {
        -double setpointNivel
        -double kpNivel
        -double setpointTemp
        -double kpTemp
        +decidir(Aquisicao aq) Atuacao
        +nome() string
    }
    class Controlador {
        -path dados
        -unique_ptr~IPoliticaControle~ politica
        -AvaliadorAlarmes avaliador
        -RepositorioEstado repositorio
        +executarCiclo() int
    }
    class Aquisicao {
        -int versao
        -string sessao
        -long ciclo
        -string timestamp
        -vector~Leitura~ leituras
        -Atuacao atuadores
        -long ultimoComando
        -optional~string~ erroComando
        -optional~string~ motivoSeguro
        -valorDoTipo(string tipo) optional~double~
        +nivel() optional~double~
        +temperatura() optional~double~
    }
    class Leitura {
        -string tag
        -string tipo
        -string unidade
        -string status
        -optional~double~ valor
        +Leitura(tag, tipo, unidade, status, valor)
        +operando() bool
    }
    class Atuacao {
        -double bomba
        -double aquecedor
        +Atuacao(double bomba, double aquecedor)
        +bomba() double
        +aquecedor() double
    }
    class Validador {
        +deJson(json j) Aquisicao$
    }
    class GerenciadorJson {
        +ler(path caminho) json$
        +gravarAtomico(path caminho, json j) void$
    }
    class Telemetria {
        +montar(Aquisicao aq, vector~Alarme~ alarmes) json$
    }
    class Comando {
        -string sessao
        -long id
        -Atuacao atuacao
        +getId() long
        +getAtuacao() Atuacao
        +paraJson() json
        +confirmadoPor(Aquisicao aq) bool
    }
    class EstadoControlador {
        -string sessao
        -long ultimoCiclo
        -long ultimoIdEmitido
        +jaProcessou(Aquisicao aq) bool
        +ehAntiga(Aquisicao aq) bool
        +proximoId(Aquisicao aq) long
        +registrar(long ciclo, long id) void
        +reiniciar(string sessao) void
    }
    class RepositorioEstado {
        -path caminho
        +carregar() EstadoControlador
        +salvar(EstadoControlador e) void
    }
    class AvaliadorAlarmes {
        -vector~RegraLimite~ regras
        +avaliar(Aquisicao aq) vector~Alarme~
    }
    class RegraLimite {
        -string codigo
        -string tipo
        -double limite
        -bool acima
        -string severidade
        -string mensagem
        +avaliar(Aquisicao aq) optional~Alarme~
    }
    class Alarme {
        +string codigo
        +string mensagem
        +string severidade
    }
    class runtime_error
    class ErroContrato
    class ErroArquivo

    IPoliticaControle <|.. PoliticaLigaDesliga
    IPoliticaControle <|.. PoliticaProporcional
    Controlador "1" *-- "1" IPoliticaControle : estratégia
    Controlador *-- AvaliadorAlarmes
    Controlador *-- RepositorioEstado
    Controlador ..> GerenciadorJson : lê e grava
    Controlador ..> Validador : valida
    Controlador ..> Comando : cria
    Controlador ..> Telemetria : monta
    Telemetria ..> Alarme : serializa
    Validador ..> Aquisicao : cria
    Aquisicao "1" *-- "2..*" Leitura
    Aquisicao *-- Atuacao : observada
    Comando *-- Atuacao : solicitada
    RepositorioEstado ..> EstadoControlador : carrega e salva
    AvaliadorAlarmes "1" *-- "*" RegraLimite
    AvaliadorAlarmes ..> Alarme : produz
    runtime_error <|-- ErroContrato
    runtime_error <|-- ErroArquivo
    Validador ..> ErroContrato : lança
    GerenciadorJson ..> ErroArquivo : lança
    GerenciadorJson ..> ErroContrato : lança (JSON malformado)
```

### Supervisório (Python)

```mermaid
classDiagram
    direction TB
    class Leitura {
        <<dataclass>>
        +str tag
        +str tipo
        +Optional~float~ valor
        +str unidade
        +str status
    }
    class Alarme {
        <<dataclass>>
        +str codigo
        +str mensagem
        +str severidade
    }
    class Telemetria {
        <<dataclass>>
        +str sessao
        +int ciclo
        +datetime timestamp
        +list~Leitura~ leituras
        +dict atuadores
        +int ultimo_comando
        +str erro_comando
        +str motivo_seguro
        +list~Alarme~ alarmes
        +int comando_id
        +str politica
        +leitura(str tipo) Leitura
        +comando_confirmado() bool
        +de_dict(dict d) Telemetria$
    }
    class ErroTelemetria
    class ResultadoLeitura {
        <<dataclass>>
        +str situacao
        +Telemetria telemetria
        +str mensagem
    }
    class LeitorTelemetria {
        -Path diretorio
        +ler() ResultadoLeitura
    }
    class Situacao {
        <<dataclass>>
        +str estado
        +float idade_s
    }
    class DiagnosticoAquisicao {
        -float limite_s
        +avaliar(Telemetria t, datetime agora) Situacao
    }
    class RepositorioHistorico {
        -Path caminho
        +registrar(Telemetria t) bool
        +consultar(str sessao, int limite) list~dict~
        +sessoes() list~str~
        +exportar_csv(list linhas) str
    }
    class App {
        <<app.py>>
        +main() None
    }

    Telemetria "1" *-- "*" Leitura
    Telemetria "1" *-- "*" Alarme
    Telemetria ..> ErroTelemetria : lança
    LeitorTelemetria ..> ResultadoLeitura : devolve
    ResultadoLeitura o-- Telemetria
    DiagnosticoAquisicao ..> Situacao : devolve
    RepositorioHistorico ..> Telemetria : registra
    App ..> LeitorTelemetria
    App ..> DiagnosticoAquisicao
    App ..> RepositorioHistorico
```

Legenda: triângulo vazado com linha tracejada = implementa interface; triângulo
vazado com linha cheia = herança; losango cheio = composição; losango vazado =
agregação; seta tracejada = dependência (usa, cria, lança).

### Mudanças em relação ao rascunho da etapa 00

| Rascunho | Implementado | Motivo |
| --- | --- | --- |
| `ValidadorAquisicao` | `Validador` | nome mais curto; continua sendo o único lugar com as regras do `planta.json` |
| `ArquivoJson` | `GerenciadorJson` | mesmo papel (ler e gravar atômico); `ler` também lança `ErroContrato` para JSON malformado |
| — | `Telemetria` (C++) | separar a montagem do `telemetria.json` do `Controlador` |
| `Alarme::paraJson()` | removido | a serialização ficou toda em `Telemetria::montar` |
| `Leitura` com campos públicos | campos privados + validação no construtor | uma `Leitura` inválida nunca existe |
| `Telemetria` (Python) só com os campos da aquisição | + `comando_id`, `politica`, `leitura()`, `comando_confirmado()` | a tela mostra o pedido e se a planta o confirmou |
| telemetria só com os campos do contrato | + `comando_solicitado {id, atuadores}` e `politica` | separar a atuação **solicitada** da **observada**, como o contrato pede |

## 4. Padrões de projeto previstos

| Padrão | Problema resolvido | Alternativa mais simples e por que não |
| --- | --- | --- |
| Strategy | trocar a lei de controle sem mexer no `Controlador` | `enum` + `switch` no `Controlador`: cada política nova mexe no orquestrador e não dá para testar a política isolada |
| Command | ligar cada solicitação de atuação a um id que a planta confirma | gravar só os dois números: perde-se o id e não dá para saber qual pedido foi aplicado |
| Repository | isolar o SQLite da tela, com identidade sessão/ciclo | `sqlite3` direto no `app.py`: não dá para testar sem abrir o Streamlit |

## 5. Ordem de implementação

| Etapa | Branch | Conteúdo |
| --- | --- | --- |
| 00 | `projeto/00-ambiente` | ambiente, cenário e este rascunho de UML |
| 01 | `projeto/01-aquisicao` | domínio, validação, arquivo JSON, alarmes, telemetria; testes autorais C++ |
| 02 | `projeto/02-controle` | políticas, comando, estado do controlador; testes das políticas e do id |
| 03 | `projeto/03-supervisor` | módulos Python, tela, gráficos, SQLite, CSV; testes autorais Python |
| 04 | `projeto/04-entrega` | matriz de testes, UML final, AI_LOG, cobertura, ensaio da demonstração |
