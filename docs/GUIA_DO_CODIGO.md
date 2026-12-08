# Guia do código, explicado do zero

Este guia explica o projeto inteiro em linguagem simples. Ele foi feito para ser
lido do começo ao fim, como um texto, por quem quer **entender** o código, e não
só usá-lo. Os termos técnicos aparecem só quando são necessários e sempre vêm
explicados. Se uma palavra estranhar, procure no [dicionário](#10-dicionário-de-c-e-python-usado-no-código)
no fim do guia.

Ordem sugerida de leitura:

1. Seções 1 a 3: a ideia geral e a história de um ciclo (≈ 10 min). **Comece aqui.**
2. Seções 4 e 5: cada arquivo do código, um por um.
3. Seções 6 a 9: padrões, erros, testes e cobertura.
4. Seção 11: perguntas prováveis na apresentação, com respostas.

---

## 1. A ideia em um minuto

Pense numa **caixa d'água com uma resistência elétrica**:

- tem uma **bomba** que enche a caixa (0% desligada, 100% no máximo);
- tem um **aquecedor** que esquenta a água (0% a 100%);
- tem dois **sensores**: um mede o **nível** da água (em %) e outro a **temperatura** (em °C);
- a água vai sendo consumida sozinha (o nível cai) e esfria sozinha (a temperatura volta para 20 °C).

Queremos que a caixa fique com **nível perto de 60%** e **temperatura perto de 40 °C**.
Esses valores-alvo se chamam **setpoints**.

O projeto tem **três programas separados**, cada um com um trabalho:

| Programa | Linguagem | Papel | Analogia |
|---|---|---|---|
| **Planta** (`planta/`) | Python, já veio pronta | finge ser a caixa d'água: gera as medições e obedece aos comandos | a caixa d'água de verdade |
| **Controlador** (`controlador/`) | C++, **feito por mim** | lê as medições, decide quanto ligar bomba e aquecedor, avisa problemas | o "cérebro" do termostato |
| **Supervisório** (`supervisor/`) | Python + Streamlit, **feito por mim** | mostra tudo numa página web, guarda o histórico e faz gráficos | o painel na parede da sala de controle |

Os três **não conversam diretamente**. Eles deixam **bilhetes** (arquivos JSON)
na pasta `dados/`, e cada um lê o bilhete que lhe interessa.

---

## 2. Os bilhetes (arquivos JSON) e quem escreve cada um

```text
              planta.json                         telemetria.json
  PLANTA  ───────────────────►  CONTROLADOR  ───────────────────►  SUPERVISÓRIO
    ▲                              │                                    │
    │      comando_planta.json     │                                    ▼
    └──────────────────────────────┘                              historico.db
                                   │                              (banco SQLite)
                                   ▼
                        controlador_estado.json
                       (a "memória" do controlador)
```

| Arquivo | Quem escreve | Quem lê | O que tem dentro, em palavras simples |
|---|---|---|---|
| `planta.json` | planta | controlador | "agora o nível é 48,5%, a temperatura é 26,2 °C, estou aplicando bomba 0% e aquecedor 0%, e o último pedido que aceitei foi o nº 3" |
| `comando_planta.json` | controlador | planta | "pedido nº 4: ligue a bomba em 100% e o aquecedor em 100%" |
| `telemetria.json` | controlador | supervisório | tudo do `planta.json`, já conferido, **mais** a lista de alarmes, o pedido que o controlador fez e o nome da política usada |
| `controlador_estado.json` | controlador | controlador | "a última rodada que eu processei foi a 12, e o último pedido que mandei foi o nº 4" |
| `historico.db` | supervisório | supervisório | todas as medições já vistas, para fazer os gráficos |

**Regra de ouro: cada arquivo tem um único escritor.** Assim, dois programas
nunca brigam escrevendo no mesmo arquivo.

### O que é JSON?

É um formato de texto para guardar dados organizados. Parece um dicionário do Python:

```json
{
  "versao": 1,
  "sessao": "a1b2c3",
  "ciclo": 12,
  "timestamp": "2026-10-21T18:00:00Z",
  "leituras": [
    {"tag": "LT-01", "tipo": "nivel", "valor": 48.5, "unidade": "%", "status": "operando"},
    {"tag": "TT-01", "tipo": "temperatura", "valor": 26.2, "unidade": "C", "status": "operando"}
  ],
  "atuadores": {"bomba": 0.0, "aquecedor": 0.0},
  "ultimo_comando": 0,
  "erro_comando": null,
  "motivo_seguro": "sem_arquivo"
}
```

Esse é um `planta.json`. Campo por campo:

| Campo | Significado |
|---|---|
| `versao` | versão do formato; sempre 1 |
| `sessao` | um código que **muda toda vez que a planta é reiniciada**. Serve para saber "ainda é a mesma rodada de simulação?" |
| `ciclo` | número da rodada da planta: 1, 2, 3... (uma por segundo). **Sessão + ciclo identificam uma medição sem ambiguidade** |
| `timestamp` | data e hora da medição, em UTC |
| `leituras` | a lista de sensores. `tag` é o "nome de placa" do sensor (LT = *level transmitter*, TT = *temperature transmitter*) |
| `status` | `operando` (o sensor funciona) ou `falha` (quebrou; aí `valor` vem `null`, isto é, vazio) |
| `atuadores` | o que a planta **está aplicando de verdade** agora |
| `ultimo_comando` | o número do último pedido que a planta **aceitou** |
| `erro_comando` | se a planta recusou um pedido, o motivo; senão `null` |
| `motivo_seguro` | se a planta desligou tudo por segurança, o motivo (`sem_arquivo`, `comando_invalido`, `comando_expirado`); senão `null` |

### Por que "fotografia" (snapshot)?

Cada arquivo guarda **só o estado mais recente**. A cada ciclo a planta apaga o
`planta.json` antigo e escreve um novo. Não é um diário, é uma foto. Por isso o
histórico precisa ser guardado em outro lugar (o banco SQLite do supervisório).

### Escrita "atômica" (sem leitor pegar arquivo pela metade)

Se o controlador escrevesse direto no `telemetria.json`, o supervisório poderia
ler o arquivo **no meio da escrita** e ver um JSON cortado. Para evitar isso,
todo mundo grava primeiro num arquivo temporário (`telemetria.json.tmp`) e
depois **renomeia** por cima do verdadeiro. Renomear é instantâneo: quem lê vê
o arquivo velho inteiro ou o novo inteiro, nunca um pedaço.

---

## 3. A história de um ciclo, passo a passo

Vamos acompanhar **uma volta completa** com números de verdade. Usaremos a
política liga/desliga (histerese).

**Situação:** a planta está no ciclo 12, nível 48,5%, temperatura 26,2 °C,
bomba e aquecedor desligados, e o último pedido aceito foi o nº 3.

### Passo 1: a planta publica a foto

A planta grava o `planta.json` com os valores acima.

### Passo 2: o controlador lê o arquivo (`GerenciadorJson::ler`)

O controlador abre `dados/planta.json` e transforma o texto num objeto JSON
na memória.
- Se o arquivo **não existe**: erro "aquisição indisponível" e o programa sai com **código 2**.
- Se o texto **não é JSON válido** (ex.: cortado): erro e **código 3**.

### Passo 3: o controlador confere tudo (`Validador::deJson`)

O validador olha **campo por campo**: tem `versao`? é o número 1? `ciclo` é um
inteiro maior que 0? o nível vem com tag `LT-01` e unidade `%`? o valor está
entre 0 e 100? tem exatamente uma leitura de nível e uma de temperatura? etc.
- Se **qualquer coisa** estiver errada: mensagem dizendo **qual campo**, e **código 3**.
  O controlador **não grava nada**, então a telemetria anterior (que era válida) continua lá.
- Se estiver tudo certo, o JSON vira um objeto `Aquisicao` (seção 4.3), que é
  muito mais fácil e seguro de usar do que o JSON cru.

### Passo 4: o controlador lembra do passado (`RepositorioEstado::carregar`)

Lê o `controlador_estado.json`: "a última vez processei o ciclo 11 da sessão
a1b2c3 e mandei o pedido nº 3".
- Se a **sessão mudou** (a planta foi reiniciada), esquece tudo e recomeça do zero.
- Se o arquivo de estado **sumiu ou está corrompido**, começa vazio; não é erro grave.

### Passo 5: é uma foto nova? (`jaProcessou` e `ehAntiga`)

- Ciclo **igual** ao último processado (12 = 12)? Já vi essa foto. **Não faço nada** e saio com código 0.
  (Importante: não mando o mesmo pedido de novo, porque isso "enganaria" o temporizador da planta.)
- Ciclo **menor** que o último (ex.: 10 depois do 12)? Foto velha. Erro "aquisição antiga", **código 4**.
- Ciclo **maior** (12 > 11)? Foto nova. Segue.

### Passo 6: alarmes (`AvaliadorAlarmes::avaliar`)

Compara os valores com os limites:
nível 48,5 não é < 20 nem > 90; temperatura 26,2 não é > 50; nenhum sensor em falha;
`motivo_seguro` = "sem_arquivo", então **gera o alarme `MODO_SEGURO`** (aviso).

### Passo 7: decidir a atuação (a política, `decidir`)

A liga/desliga olha:
- nível 48,5 está **abaixo** de 55 (60 − 5) → **bomba 100%**;
- temperatura 26,2 está **abaixo** de 38 (40 − 2) → **aquecedor 100%**.

O número do pedido é `max(último que mandei, último que a planta aceitou) + 1`
= max(3, 3) + 1 = **4**.

### Passo 8: mandar o pedido (`Comando::paraJson` + `gravarAtomico`)

Grava `comando_planta.json`:

```json
{"versao": 1, "sessao": "a1b2c3", "id": 4, "atuadores": {"bomba": 100.0, "aquecedor": 100.0}}
```

### Passo 9: publicar a telemetria (`Telemetria::montar`)

Grava `telemetria.json` com tudo da foto conferida, mais:
- `"alarmes": [{"codigo": "MODO_SEGURO", ...}]`
- `"comando_solicitado": {"id": 4, "atuadores": {"bomba": 100, "aquecedor": 100}}`
- `"politica": "histerese"`

Repare: `atuadores` (o que a planta **está fazendo**) fica **separado** de
`comando_solicitado` (o que o controlador **pediu**). São coisas diferentes!

### Passo 10: anotar na memória (`registrar` + `salvar`)

Grava `controlador_estado.json`: "processei o ciclo 12, mandei o pedido nº 4".

### Passo 11: a planta obedece (próximo segundo)

No ciclo 13, a planta lê o pedido nº 4, confere (sessão certa? id maior que 3?
valores entre 0 e 100?), aplica e publica `ultimo_comando: 4` com bomba 100 e
aquecedor 100. **Só agora o pedido está confirmado.** Escrever o arquivo não
prova nada; quem confirma é a planta devolvendo o número.

### Passo 12: o supervisório mostra

A página lê `telemetria.json`, confere, calcula "há quantos segundos foi essa
medição", guarda no banco (se ainda não estiver lá), mostra a tabela, os
alarmes, o estado do pedido ("confirmado" ou "aguardando a planta") e os gráficos.

### E se ninguém mandar pedido novo?

A planta tem um temporizador: **depois de 5 ciclos sem pedido novo**, ela
desliga bomba e aquecedor sozinha (modo seguro `comando_expirado`). Por isso
o controlador precisa mandar um pedido novo a cada foto nova.

---

## 4. O controlador (C++), arquivo por arquivo

### Como o C++ está organizado

Cada classe tem **dois arquivos**:
- `.hpp` (cabeçalho): a "vitrine", com o **nome** da classe, o que ela guarda e quais funções tem;
- `.cpp`: a "cozinha", onde está o **código** de cada função.

Outros arquivos que usam a classe só incluem o `.hpp` (com `#include`).

A ordem abaixo vai das peças pequenas para as grandes, que é a ordem em que
foram construídas.

### 4.1 `Atuacao` — dois percentuais válidos

**Arquivos:** [Atuacao.hpp](../controlador/Atuacao.hpp), [Atuacao.cpp](../controlador/Atuacao.cpp)

**Para que serve:** guardar "bomba X% e aquecedor Y%".

**O que guarda:** `bomba_` e `aquecedor_` (números com vírgula, `double`).

**A regra:** no construtor (a função que "nasce" o objeto), se algum valor for
menor que 0, maior que 100 ou não for um número de verdade (`NaN`, infinito),
ele **lança um erro** (`throw`) e o objeto **nem chega a existir**.

**Por que assim:** se existe um objeto `Atuacao`, ele **com certeza** é válido.
Ninguém precisa conferir de novo em outro lugar. Essa ideia, "objeto que não
pode existir inválido", aparece no projeto inteiro.

**Funções:** `bomba()` e `aquecedor()` só devolvem os valores (são "getters").
O `const` depois delas promete que elas não mudam o objeto.

**É usada em dois papéis diferentes:**
- dentro da `Aquisicao`: a atuação **observada** (o que a planta está fazendo);
- dentro do `Comando`: a atuação **solicitada** (o que o controlador pede).

**Testes:** `tests/cpp/autorais_atuacao.cpp`, com valor normal, 0 e 100 aceitos,
101 e −90 recusados e NaN recusado.

### 4.2 `Leitura` — uma medição de um sensor

**Arquivos:** [Leitura.hpp](../controlador/Leitura.hpp), [Leitura.cpp](../controlador/Leitura.cpp)

**O que guarda:** `tag_` ("LT-01"), `tipo_` ("nivel"), `unidade_` ("%"),
`status_` ("operando" ou "falha") e `valor_`.

**O `valor_` é um `std::optional<double>`.** Pense numa **caixinha que pode
estar vazia**. Quando o sensor está em falha, o JSON traz `null` e a caixinha
fica vazia. Isso é muito melhor do que usar 0 para dizer "sem valor", porque 0%
é um nível possível! Com a caixinha vazia não dá para confundir "sensor quebrado"
com "tanque vazio".

**As regras do construtor:**
- tag vazia → erro;
- `operando` → o valor **tem que existir** e estar entre 0 e 100;
- `falha` → o valor **tem que estar vazio**;
- qualquer outro status → erro.

**Função extra:** `operando()` devolve verdadeiro se o sensor está funcionando.

**Testes:** `tests/cpp/autorais_leitura.cpp` (inclui os limites 0 e 100, o 100,5, o −0,1, o NaN e a falha com valor).

### 4.3 `Aquisicao` — a foto inteira de um ciclo

**Arquivos:** [Aquisicao.hpp](../controlador/Aquisicao.hpp), [Aquisicao.cpp](../controlador/Aquisicao.cpp)

**O que guarda:** os 9 campos do `planta.json` (versão, sessão, ciclo,
timestamp, lista de leituras, atuação observada, último comando, erro de comando
e motivo de modo seguro). As leituras ficam num `std::vector<Leitura>`, que é
uma **lista** (como a lista do Python), porque no JSON elas também vêm numa lista.

**Regras:** versão tem que ser 1, sessão não vazia, ciclo maior que 0, último
comando não negativo.

**Detalhe técnico:** o construtor usa a **lista de inicialização** (aquela parte
`: versao_(versao), sessao_(sessao), ...` antes das chaves). Ela é obrigatória
aqui porque `Atuacao` não tem um "construtor vazio": não dá para criar uma
`Atuacao` sem dizer os valores, então ela precisa ser criada já com eles.

**As funções mais usadas:**
- `nivel()` e `temperatura()` devolvem a medição como caixinha (`optional`).
  Se o sensor estiver em falha, a caixinha vem **vazia**. Assim um sensor
  quebrado **nunca vira medição falsa**.
- Por dentro, as duas usam `valorDoTipo(tipo)`, que percorre a lista de
  leituras procurando a do tipo pedido. Ela é `private` (só a própria classe usa).

**Testes:** `tests/cpp/autorais_aquisicao.cpp`.

### 4.4 `ErroArquivo` e `ErroContrato` — dois tipos de erro

**Arquivos:** [ErroArquivo.hpp](../controlador/ErroArquivo.hpp), [ErroContrato.hpp](../controlador/ErroContrato.hpp)

São classes minúsculas que **herdam** de `std::runtime_error` (o erro padrão do C++).
Herdar quer dizer "é um tipo de": um `ErroArquivo` **é um** `runtime_error`, só
que com nome próprio.

**Por que dois tipos?** Para o controlador saber **qual código de saída** usar:
- `ErroArquivo` = o arquivo não existe ou não deu para gravar → **código 2**;
- `ErroContrato` = o arquivo existe, mas o conteúdo está errado → **código 3**.

Lá no `Controlador`, dois `catch` separados pegam cada tipo e devolvem o código certo.

### 4.5 `GerenciadorJson` — ler e gravar arquivos JSON

**Arquivos:** [GerenciadorJson.hpp](../controlador/GerenciadorJson.hpp), [GerenciadorJson.cpp](../controlador/GerenciadorJson.cpp)

Só tem duas funções, as duas `static` (podem ser chamadas sem criar um objeto:
`GerenciadorJson::ler(...)`).

- **`ler(caminho)`**:
  1. abre o arquivo com `std::ifstream` ("fluxo de entrada de arquivo"); se não abrir, `ErroArquivo`;
  2. joga o conteúdo inteiro num `std::stringstream` (um "texto em memória");
  3. pede à biblioteca nlohmann/json para transformar o texto em JSON (`parse`);
     se o texto estiver quebrado, a biblioteca lança `parse_error`, que é
     convertido em `ErroContrato`.
- **`gravarAtomico(caminho, documento)`**: escreve em `caminho.tmp` e depois
  usa `std::filesystem::rename` para trocar pelo arquivo verdadeiro (a escrita
  atômica explicada na seção 2).

**A biblioteca JSON:** o C++ não sabe ler JSON sozinho. Usamos a
[nlohmann/json](https://github.com/nlohmann/json) v3.12.0, que é um arquivo
único (`controlador/vendor/nlohmann/json.hpp`) copiado para dentro do projeto.
Por isso não precisa instalar nada.

### 4.6 `Validador` — o porteiro do `planta.json`

**Arquivos:** [Validador.hpp](../controlador/Validador.hpp), [Validador.cpp](../controlador/Validador.cpp)

É **o único lugar** que conhece as regras do formato do `planta.json`. Recebe
o JSON cru e devolve uma `Aquisicao`, ou lança `ErroContrato` dizendo **qual campo** está errado.

No começo do `.cpp` há **funções de ajuda** dentro de um `namespace { }` sem
nome. Isso só significa "essas funções são internas deste arquivo, ninguém de fora vê".

| Função de ajuda | O que faz |
|---|---|
| `campo(j, nome)` | confere se o campo existe; se não, "campo ausente: nome" |
| `inteiro(j, nome)` | pega o campo e confere se é número inteiro |
| `texto(j, nome)` | pega o campo e confere se é texto |
| `textoOuNulo(j, nome)` | aceita texto ou `null` (devolve caixinha vazia) |
| `numero(j, nome)` | pega o campo e confere se é número (inteiro ou com vírgula) |
| `timestampValido(t)` | compara o texto com o molde `0000-00-00T00:00:00Z`, posição por posição: onde o molde tem `0` precisa ser dígito, o resto precisa ser igual |
| `lerLeitura(l)` | junta tudo para uma leitura: pega os 5 campos, confere a combinação tipo + tag + unidade (nível só com LT-01 e %; temperatura só com TT-01 e C) e cria a `Leitura` |

A função principal, `deJson`, segue a ordem do arquivo: envelope (versão,
sessão, ciclo, timestamp), leituras (exatamente um nível e uma temperatura),
atuadores (exatamente bomba e aquecedor), último comando, erro de comando e
motivo seguro (só os três motivos conhecidos).

**Truque importante:** `Leitura`, `Atuacao` e `Aquisicao` lançam
`std::invalid_argument` quando algo está errado. O validador **captura** esse
erro e o **transforma** em `ErroContrato`. Assim, para o resto do programa,
"qualquer problema no conteúdo" é sempre `ErroContrato` → código 3.

**Testes:** `tests/cpp/autorais_validador.cpp`, que recusa **17 documentos inválidos** diferentes.

### 4.7 `Alarmes` — `Alarme`, `RegraLimite` e `AvaliadorAlarmes`

**Arquivos:** [Alarmes.hpp](../controlador/Alarmes.hpp), [Alarmes.cpp](../controlador/Alarmes.cpp)

- **`Alarme`**: só guarda `codigo`, `mensagem` e `severidade` ("aviso" ou "critico").
- **`RegraLimite`**: uma regra do tipo "nível abaixo de 20". As três regras de
  limite são iguais, só mudam os números, então é **uma classe só** configurada
  por parâmetros (código, grandeza, limite, se dispara acima ou abaixo,
  severidade e mensagem). `avaliar` devolve uma caixinha com o alarme se a
  regra disparou, ou vazia se não disparou (ou se o sensor está em falha).
- **`AvaliadorAlarmes`**: no construtor cria as três regras e, em `avaliar`,
  roda todas e acrescenta os alarmes especiais:

| Código | Quando dispara | Severidade |
|---|---|---|
| `NIVEL_BAIXO` | nível **< 20** | aviso |
| `NIVEL_ALTO` | nível **> 90** | crítico |
| `TEMPERATURA_ALTA` | temperatura **> 50** | crítico |
| `SENSOR_FALHA` | algum sensor com status `falha` (um alarme só, mesmo se os dois falharem) | crítico |
| `MODO_SEGURO` | `motivo_seguro` não é `null` | aviso |
| `COMANDO_REJEITADO` | `erro_comando` não é `null` | aviso |

**Fronteira estrita:** exatamente 20,0 **não** é "abaixo de 20"; 19,9 é. Por
isso o código usa `<` e `>`, e não `<=` e `>=`.

**Testes:** `tests/cpp/autorais_alarmes.cpp` (20,0 × 19,9; 90,0 × 90,1;
50,0 × 50,1; sensor em falha; modo seguro; comando rejeitado).

### 4.8 `Telemetria` — o caminho de volta (objeto → JSON)

**Arquivos:** [Telemetria.hpp](../controlador/Telemetria.hpp), [Telemetria.cpp](../controlador/Telemetria.cpp)

Faz o contrário do validador: pega a `Aquisicao` já conferida e a lista de
alarmes e **monta o JSON** do `telemetria.json`. O JSON da nlohmann funciona
como um dicionário do Python: `t["ciclo"] = aq.ciclo();`.

Quando a caixinha está vazia (sensor em falha, sem erro de comando etc.), grava
`nullptr`, que no arquivo vira `null`. (Usar `NULL` gravaria `0`, um erro que
aconteceu e foi corrigido.)

### 4.9 `Politicas` — as duas formas de decidir (padrão **Strategy**)

**Arquivos:** [Politicas.hpp](../controlador/Politicas.hpp), [Politicas.cpp](../controlador/Politicas.cpp)

**`IPoliticaControle`** é uma **interface**: um "contrato" que diz "toda política
precisa ter `decidir(aquisicao)` que devolve uma `Atuacao`, e `nome()`". Ela não
tem código de verdade; as funções terminam com `= 0` (o C++ chama isso de
**virtual pura**), o que obriga quem herdar a escrevê-las.

Duas classes cumprem esse contrato:

**`PoliticaLigaDesliga` (histerese)**, com parâmetros 60 ± 5 para o nível e 40 ± 2 para a temperatura:

```text
nível < 55        → bomba 100% (liga)
nível > 65        → bomba 0%   (desliga)
entre 55 e 65     → mantém o que a planta está aplicando agora
```

Por que "manter" no meio? Sem essa faixa, perto de 60 a bomba ficaria ligando e
desligando a cada segundo (isso estraga motores de verdade). A faixa se chama
**histerese**. E "manter" usa o valor que a **planta informa** (`atuadores`), não uma
variável na memória, porque com `--uma-vez` cada execução é um programa novo e a
memória se perde.

**`PoliticaProporcional`**, com ganho 10:

```text
bomba = 10 × (60 − nível), limitado entre 0 e 100
```

Quanto mais longe do alvo, mais forte. Nível 58 → 10 × 2 = 20%. Nível 40 →
10 × 20 = 200 → limitado a 100%. A função `saturar` faz esse "limitar".

**Diferença na prática:** com nível 58 e temperatura 39 (e tudo desligado), a
liga/desliga **mantém 0% e 0%** (está dentro da faixa), e a proporcional pede
**20% e 10%**.

**Limitação conhecida da proporcional:** ela estabiliza **um pouco abaixo** do
alvo (nível ≈ 56,7%, temperatura ≈ 35,8 °C). Perto do alvo ela pede pouca
potência, insuficiente para vencer o consumo. Isso é normal em controle só
proporcional (chama-se **erro em regime**).

**Sensor em falha:** as duas políticas desligam o atuador daquele sensor (0%), por segurança.

**Testes:** `tests/cpp/autorais_politicas.cpp`.

### 4.10 `Comando` — um pedido com número (padrão **Command**)

**Arquivos:** [Comando.hpp](../controlador/Comando.hpp), [Comando.cpp](../controlador/Comando.cpp)

Guarda `sessao`, `id` (o número do pedido) e a `Atuacao` **solicitada**.

- `paraJson()` monta o conteúdo do `comando_planta.json`;
- `confirmadoPor(aquisicao)` responde "a planta já aceitou este pedido?":
  verdadeiro se a sessão é a mesma **e** `ultimo_comando >= id`.
  É `>=` e não `==` porque a planta informa o **maior** número aceito: se ela
  já aceitou o 5, então o 4 também passou.

**Testes:** `tests/cpp/autorais_comando.cpp`.

### 4.11 `Estado` — a memória entre execuções (padrão **Repository**)

**Arquivos:** [Estado.hpp](../controlador/Estado.hpp), [Estado.cpp](../controlador/Estado.cpp)

**`EstadoControlador`** guarda `sessao`, `ultimoCiclo` e `ultimoIdEmitido`, e responde:

| Função | Pergunta que responde |
|---|---|
| `jaProcessou(aq)` | "é a mesma foto que eu já vi?" (mesma sessão e mesmo ciclo) |
| `ehAntiga(aq)` | "é uma foto mais velha?" (mesma sessão e ciclo menor) |
| `proximoId(aq)` | "qual número uso no próximo pedido?" → `max(ultimoIdEmitido, ultimo_comando da planta) + 1` |
| `registrar(ciclo, id)` | anota "processei este ciclo com este pedido" |
| `reiniciar(sessao)` | planta reiniciou: zera tudo e passa a acompanhar a sessão nova |

Por que o `max` no `proximoId`? Se o controlador for reiniciado e perder a
memória, o `ultimo_comando` da planta garante que o número novo é maior que
qualquer um que ela já aceitou. Assim ela não recusa o pedido.

**`RepositorioEstado`** lê e grava esse estado no `controlador_estado.json`.
Se o arquivo não existe ou está estragado, `carregar` devolve um estado **vazio**
em vez de dar erro (com o `max` acima, isso continua seguro).

**Testes:** `tests/cpp/autorais_comando.cpp` (casos 3 a 7).

### 4.12 `Controlador` — o maestro

**Arquivos:** [Controlador.hpp](../controlador/Controlador.hpp), [Controlador.cpp](../controlador/Controlador.cpp)

Guarda a pasta de dados, a **política** (como `std::unique_ptr<IPoliticaControle>`),
o avaliador de alarmes e o repositório de estado.

**Sobre o `unique_ptr`:** o controlador não sabe **qual** política vai receber
(liga/desliga ou proporcional), só sabe que é "alguma coisa que segue a
interface". Para guardar "qualquer uma delas", o C++ precisa de um **ponteiro**.
O `unique_ptr` é um ponteiro "inteligente" que apaga o objeto sozinho no final
e não pode ser copiado, só **passado adiante** (`std::move`). Por isso ele vai
na lista de inicialização do construtor.

**`executarCiclo()`** é exatamente a história da seção 3, passos 2 a 10, dentro
de um `try`. Os `catch` no final transformam os erros em códigos de saída:

| O que aconteceu | Código |
|---|---|
| deu tudo certo, ou era a mesma foto | 0 |
| `ErroArquivo` (arquivo ausente) | 2 |
| `ErroContrato` (conteúdo inválido) | 3 |
| foto antiga | 4 |

O `Controlador` chama `politica->decidir(aq)` **sem saber qual política é**.
Isso é o padrão Strategy funcionando (seção 6).

### 4.13 `main.cpp` — a porta de entrada

**Arquivo:** [main.cpp](../controlador/main.cpp)

Só lê os argumentos da linha de comando e chama o `Controlador`. **Não tem regra
de negócio**, de propósito: o Makefile não inclui o `main` nos testes, então
tudo que importa precisa estar nas classes.

| Argumento | Efeito |
|---|---|
| `--dados PASTA` | onde estão os JSON (padrão `dados`) |
| `--uma-vez` | processa uma foto e sai com o código dela |
| `--politica histerese` ou `proporcional` | escolhe a política (padrão `histerese`) |
| `--ajuda` | mostra o uso e sai com 0 |
| qualquer outra coisa | mostra o uso e sai com **código 1** |

Sem `--uma-vez`, o programa fica num laço infinito: roda um ciclo, espera
0,5 s, roda de novo... (Ctrl+C para parar). Como a planta publica a cada 1 s,
olhar a cada 0,5 s garante não perder fotos; as repetidas são ignoradas pelo `jaProcessou`.

---

## 5. O supervisório (Python), arquivo por arquivo

O supervisório **só apresenta**. Ele nunca escreve na entrada da planta e
nunca recalcula a política: quem decide é o controlador.

### 5.1 `dominio.py` — a telemetria virada objeto

**Arquivo:** [dominio.py](../supervisor/dominio.py)

- `Leitura`, `Alarme` e `Telemetria` são **dataclasses** `frozen=True`. Dataclass
  é uma classe que o Python monta sozinho a partir da lista de campos; `frozen`
  quer dizer **imutável**, isto é, depois de criada não muda (igual aos getters `const` do C++).
- `Telemetria.de_dict(d)` recebe o dicionário lido do JSON, confere (sessão
  não vazia, ciclo inteiro positivo, timestamp no formato certo, valores finitos)
  e cria o objeto. Se algo estiver errado, lança `ErroTelemetria`.
  Ela usa `type(ciclo) is int` porque, em Python, `True` também passaria como inteiro.
- `leitura("nivel")` devolve a leitura daquele tipo.
- `comando_confirmado()` responde se `ultimo_comando >= comando_id` (a mesma ideia do C++).

### 5.2 `leitor.py` — ler o arquivo sem quebrar a tela

**Arquivo:** [leitor.py](../supervisor/leitor.py)

`LeitorTelemetria(pasta).ler()` **nunca lança erro**; sempre devolve um
`ResultadoLeitura` com `situacao`:
- `"ausente"`: o arquivo não existe (a tela mostra um **aviso amarelo**);
- `"invalido"`: JSON quebrado ou campo errado (a tela mostra um **erro vermelho**);
- `"ok"`: veio junto a `telemetria` pronta para usar.

Assim o `app.py` só precisa de um `if` para cada situação.

### 5.3 `diagnostico.py` — a medição está velha?

**Arquivo:** [diagnostico.py](../supervisor/diagnostico.py)

`DiagnosticoAquisicao().avaliar(telemetria, agora)` calcula a **idade** (agora −
timestamp) e diz `"atual"` ou `"obsoleta"`. O limite é **10 segundos**
(exatamente 10,0 ainda é atual; 10,1 já é obsoleta).

- **Por que 10 s?** A planta publica a cada 1 s, então são uns 10 ciclos sem
  novidade: com certeza algo parou.
- **Por que diferente dos 5 ciclos da planta?** São coisas diferentes: os
  5 ciclos são o prazo da **planta** para desligar os atuadores; os 10 s são o
  prazo da **tela** para avisar o operador. O contrato exige que sejam diferentes.
- **Por que `agora` vem de fora?** Para o teste poder passar um horário fixo,
  sem depender do relógio do computador.

### 5.4 `repositorio.py` — o histórico no SQLite (padrão **Repository**)

**Arquivo:** [repositorio.py](../supervisor/repositorio.py)

SQLite é um banco de dados que fica **num arquivo só** (`dados/historico.db`) e
já vem com o Python. A tabela `aquisicoes` tem uma linha por medição, com sessão,
ciclo, timestamp, nível, temperatura, bomba, aquecedor, último comando, id do
pedido e a lista de alarmes.

**A chave primária é `(sessao, ciclo)`**, e isso significa que o banco **não
aceita** duas linhas com a mesma sessão e o mesmo ciclo. O comando
`INSERT OR IGNORE` diz "insira; se já existir, ignore sem erro". Então, se a
página atualizar 3 vezes mostrando o mesmo ciclo, o banco guarda **uma** linha só.

| Função | O que faz |
|---|---|
| `registrar(t)` | grava a medição; devolve `True` se era nova e `False` se já existia (`cursor.rowcount == 1`) |
| `consultar(sessao, limite=500)` | as últimas 500 medições da sessão, em ordem de ciclo |
| `sessoes()` | a lista de sessões gravadas, da mais recente para a mais antiga |
| `exportar_csv(linhas)` | transforma as linhas em texto CSV (abre no Excel) |

A tela **nunca escreve SQL**; só chama essas funções. É isso que o padrão Repository resolve.

### 5.5 `app.py` — a página

**Arquivo:** [app.py](../supervisor/app.py)

Streamlit é uma biblioteca que transforma um script Python numa página web.
**Toda vez que algo muda na página, o script roda de novo do começo**.

O `main()` faz, em ordem:
1. descobre a pasta de dados (variável `POO_DADOS`, ou `dados`);
2. lê a telemetria (`LeitorTelemetria`);
3. se `ausente` → aviso; se `invalido` → erro;
4. se `ok` → calcula a idade (`DiagnosticoAquisicao`); **só registra no banco se
   estiver atual** (uma foto velha não é medição nova); mostra a parte atual;
5. mostra o histórico: escolha de sessão, gráfico de nível, gráfico de
   temperatura e botão **Exportar CSV**;
6. na barra lateral, um botão opcional "Atualizar a cada 2 s".

`mostrar_atual` desenha: sessão e ciclo, idade (ou aviso de obsoleta), a tabela
de leituras com unidade, bomba e aquecedor **aplicados**, o pedido nº X
("confirmado" ou "aguardando a planta") e os alarmes (🔴 crítico, 🟡 aviso).

---

## 6. Os padrões de projeto, com analogias

| Padrão | Onde | Analogia | Que problema resolve | O que seria sem ele |
|---|---|---|---|---|
| **Strategy** | `IPoliticaControle`, `PoliticaLigaDesliga`, `PoliticaProporcional` | um **liquidificador** com lâminas trocáveis: o motor (Controlador) é o mesmo, a lâmina (política) muda | trocar a forma de decidir **sem mexer** no `Controlador` | um `if/switch` dentro do `Controlador`; cada política nova mexeria nele, e não daria para testar uma política sozinha |
| **Command** | `Comando` | uma **comanda de restaurante numerada**: o garçom sabe se o pedido nº 4 saiu da cozinha | dar identidade a cada pedido para saber se a planta aplicou **aquele** pedido | mandar só "bomba 100, aquecedor 100": impossível saber se a planta aplicou o pedido de agora ou um antigo |
| **Repository** | `RepositorioEstado` (C++) e `RepositorioHistorico` (Python) | um **arquivista**: você pede "me dá a ficha X" e não precisa saber em que gaveta ela está | esconder **como** os dados são guardados (arquivo JSON / SQLite) | código de arquivo e SQL espalhado pelo `Controlador` e pelo `app.py`, difícil de testar |

Também aparecem duas ideias de orientação a objetos:
- **encapsulamento**: os campos são `private` e o objeto confere suas próprias
  regras no construtor (`Atuacao`, `Leitura`, `Aquisicao`), então nunca existe objeto inválido;
- **polimorfismo**: o `Controlador` chama `politica->decidir(...)` e o C++
  escolhe, na hora, o código da política certa (graças ao `virtual`).

---

## 7. O que acontece quando algo dá errado

| Situação | O que o sistema faz |
|---|---|
| planta não está rodando (sem `planta.json`) | controlador: "aquisição indisponível", código 2, não grava nada. Tela: aviso amarelo "telemetria.json não existe" |
| `planta.json` cortado ou com campo errado | controlador: diz qual campo, código 3, **não sobrescreve** a telemetria válida anterior |
| mesmo ciclo lido de novo | controlador não faz nada (código 0); **não reenvia** o pedido |
| ciclo mais velho que o último | controlador: "aquisição antiga", código 4 |
| planta reiniciada (sessão nova) | controlador esquece o estado anterior e recomeça os pedidos a partir de `ultimo_comando + 1` |
| controlador reiniciado no meio | usa `max(último emitido, último aceito) + 1`; não repete número |
| `controlador_estado.json` corrompido | trata como vazio; segue normalmente |
| sensor em falha | alarme `SENSOR_FALHA`, o atuador daquele sensor vai a 0%, o valor aparece vazio (nunca uma medição inventada) |
| controlador parado | a planta desliga tudo após 5 ciclos (`MODO_SEGURO`); a tela, após 10 s, mostra "aquisição obsoleta" e para de gravar no histórico |
| `telemetria.json` inválido | tela mostra erro vermelho, sem quebrar |
| página atualizada várias vezes | o banco não duplica (chave sessão + ciclo) |
| argumento desconhecido no controlador | mostra o uso, código 1 |

---

## 8. Os testes: como funcionam

Há dois grupos:

**Testes fornecidos pelo professor** (`tests/test_*.py`): conferem o formato
dos arquivos e a integração básica (ex.: "o controlador gera `telemetria.json`
correto"; "a tela mostra a tabela").

**Testes autorais (meus)**:
- **C++**: `tests/cpp/autorais_*.cpp`. Cada arquivo é um pequeno programa com
  `main`. Ele usa uma função `verificar(condição, mensagem)`: se a condição for
  falsa, lança um erro com a mensagem, o programa imprime `FALHOU: ...` e sai
  com 1. Se tudo passar, imprime `OK: ...` e sai com 0. Para testar o que
  **deve dar erro**, existe a função `recusa(...)`, que tenta criar o objeto e
  devolve verdadeiro se deu erro.
- **Python**: `tests/autorais_supervisor.py`, com `unittest` (`self.assertEqual`,
  `self.assertTrue` etc.). Usa pastas temporárias para não sujar `dados/`.

Para cada objeto, tentei ter **três tipos de caso**:
- **comum**: o uso normal;
- **fronteira**: exatamente no limite (ex.: 20,0 não dispara, 19,9 dispara);
- **falha**: entrada errada que deve ser recusada.

Rodar tudo:

```bash
make test ETAPA=03 PYTHON=.venv/bin/python
```

Resultado esperado no fim: `Resumo: PASSOU; 7 executaveis autorais C++ e 10 casos autorais Python.`

A tabela completa (objeto, comportamento, teste, tipo de caso e lacuna) está na
**matriz de testes** do [README](../README.md#9-matriz-de-testes).

### Cobertura, em palavras simples

`make cobertura` roda os mesmos testes e marca **quais linhas do código foram
executadas**. Resultado:

- C++: **93,9% das linhas** e **54,6% dos ramos**;
- Python (meu código): `diagnostico.py` e `leitor.py` 100%, `repositorio.py` 95%, `dominio.py` 90%, `app.py` 80%.

"Ramos" são os caminhos de cada `if` (verdadeiro e falso). No C++ esse número
fica baixo por um motivo técnico: o compilador cria ramos escondidos para
tratar exceções em quase toda linha, e os testes não têm como passar por eles.
**Linha executada não quer dizer linha certa**: um teste pode passar por uma
linha sem conferir o resultado. Por isso cada teste confere **valores**.
A análise do que ficou de fora está no README.

---

## 9. Como rodar o sistema inteiro

Na raiz do projeto, abra **três terminais**:

```bash
# terminal 1: a planta (1 ciclo por segundo; Ctrl+C para parar)
make planta

# terminal 2: compilar e rodar o controlador em modo contínuo
make build
./build/controlador --dados dados                         # histerese (padrão)
./build/controlador --dados dados --politica proporcional # ou a proporcional

# terminal 3: a página (abre em http://localhost:8501)
make supervisor PYTHON=.venv/bin/python
```

Na página, ligue "Atualizar a cada 2 s" na barra lateral para ver os valores mudando.

---

## 10. Dicionário de C++ e Python usado no código

### C++

| Termo | Explicação simples | Exemplo no projeto |
|---|---|---|
| `class` | um molde de objeto: dados + funções | `class Atuacao{ ... };` |
| `private` / `public` | `private`: só a própria classe mexe. `public`: qualquer um usa | campos `private`, getters `public` |
| construtor | função com o mesmo nome da classe que roda quando o objeto nasce | `Atuacao(double bomba, double aquecedor)` |
| `this->x = x` | "o meu campo x recebe o parâmetro x" (mesmo nome, `this->` diferencia) | `this->sessao = sessao;` |
| lista de inicialização | `: campo(valor)` antes das chaves do construtor; obrigatória para membros sem construtor vazio ou não copiáveis | `: atuacao(atuacao)` em `Comando` |
| `Classe :: funcao` | "a função `funcao` que pertence à `Classe`" (usado no `.cpp`) | `Comando :: paraJson()` |
| `const` depois da função | promete que a função não muda o objeto | `double bomba() const;` |
| `const Tipo&` no parâmetro | passa o objeto "por referência" (sem copiar) e promete não mudar | `decidir(const Aquisicao& aq)` |
| `std::string` | texto | `"LT-01"` |
| `double` / `long` / `int` / `bool` | número com vírgula / inteiro grande / inteiro / verdadeiro-falso | `double bomba_` |
| `std::vector<T>` | lista (como a do Python) | `std::vector<Leitura>` |
| `std::optional<T>` | caixinha que pode estar vazia; `has_value()` pergunta, `*x` abre | `std::optional<double> valor_` |
| `std::nullopt` | a caixinha vazia | `return std::nullopt;` |
| `throw` | lança um erro e interrompe a função | `throw ErroContrato("...")` |
| `try { } catch (Tipo& e) { }` | tenta; se der aquele tipo de erro, cai no `catch` | no `Controlador` |
| `e.what()` | o texto da mensagem do erro | `std::cerr << e.what()` |
| herança `: public Base` | "é um tipo de" | `class ErroArquivo : public std::runtime_error` |
| `virtual` | a função pode ser trocada pela classe filha, e o C++ escolhe a certa na hora | `virtual Atuacao decidir(...)` |
| `= 0` (virtual pura) | a classe base não tem código; a filha **tem** que escrever | interface `IPoliticaControle` |
| `override` | "estou substituindo a função da base" (o compilador confere) | `decidir(...) const override` |
| destrutor virtual | garante que o objeto filho é apagado direito quando guardado pela base | `virtual ~IPoliticaControle() = default;` |
| `std::unique_ptr<T>` | ponteiro que apaga o objeto sozinho; não copia, só move | `std::unique_ptr<IPoliticaControle> politica` |
| `std::make_unique<T>(...)` | cria o objeto e já o põe num `unique_ptr` | `std::make_unique<PoliticaProporcional>(60, 10, 40, 10)` |
| `std::move` | "passa adiante" (transfere a posse) | `politica(std::move(politica))` |
| `static` | função da classe, chamada sem criar objeto | `GerenciadorJson::ler(...)` |
| `namespace { }` | funções internas, invisíveis fora do arquivo | ajudantes do `Validador.cpp` |
| `#pragma once` | "inclua este cabeçalho só uma vez" | todo `.hpp` |
| `.hpp` × `.h` | os dois são cabeçalhos; `.hpp` indica que é C++ (não C) | |
| `std::filesystem::path` | um caminho de arquivo; `/` junta pastas | `dados / "planta.json"` |
| `std::ifstream` / `std::ofstream` | abrir arquivo para ler / escrever | `GerenciadorJson` |
| `std::cerr` | a saída de erros do terminal | mensagens "erro: ..." |
| `nullptr` | ponteiro nulo; na nlohmann/json vira `null` no arquivo | `item["valor"] = nullptr;` |

### Python

| Termo | Explicação simples | Exemplo no projeto |
|---|---|---|
| `@dataclass(frozen=True)` | classe criada a partir da lista de campos; `frozen` = imutável | `Telemetria` |
| `@staticmethod` | função da classe que não precisa de objeto | `Telemetria.de_dict` |
| `float \| None` | "um número ou nada" (a caixinha do Python) | `valor: float \| None` |
| `raise` / `try` / `except` | lançar / tentar / capturar erro | `raise ErroTelemetria(...)` |
| `with ... as banco:` | abre algo e fecha sozinho no fim (aqui, também confirma a gravação) | conexões SQLite |
| `Path` | caminho de arquivo; `/` junta pastas | `self.diretorio / "telemetria.json"` |
| `?` no SQL | lugar onde o valor entra de forma segura (evita injeção de SQL) | `VALUES (?, ?, ...)` |
| `INSERT OR IGNORE` | insere; se a chave já existe, ignora | `registrar` |
| `PRIMARY KEY (sessao, ciclo)` | o par que identifica a linha e não pode repetir | tabela `aquisicoes` |
| `st.rerun()` | pede ao Streamlit para rodar a página de novo | atualização automática |

---

## 11. Perguntas prováveis na apresentação

**Por que três programas e arquivos, e não um programa só?**
O enunciado pede processos independentes. Separar deixa cada parte testável
sozinha e permite que uma caia sem derrubar as outras (a planta entra em modo
seguro; a tela mostra "obsoleta").

**Qual a diferença entre atuação observada e solicitada?**
Observada (`atuadores`) é o que a planta **está aplicando**. Solicitada
(`comando_solicitado`) é o que o controlador **pediu**. Só são iguais depois que a
planta confirma o id.

**Como você sabe que o comando foi aplicado?**
Quando a planta devolve `ultimo_comando >= id` na mesma sessão
(`Comando::confirmadoPor` no C++ e `comando_confirmado()` no Python). Gravar o arquivo não prova nada.

**Por que não reenviar o comando quando o ciclo se repete?**
Isso renovaria o temporizador de 5 ciclos da planta, que existe justamente para
desligar tudo se o controlador travar. O contrato proíbe.

**Por que `std::optional` para o valor da leitura?**
Para diferenciar "sensor quebrado" (vazio) de "medição 0%". Usar 0 seria uma medição inventada.

**Onde está o Strategy e por que vale a pena?**
`IPoliticaControle` com duas implementações. O `Controlador` só conhece a
interface; trocar de política é um argumento (`--politica`), sem mudar o `Controlador`.
Cada política tem teste próprio.

**Por que a proporcional não chega exatamente a 60%?**
Perto de 60 ela pede pouca bomba (10 × erro). O equilíbrio acontece quando a bomba
compensa o consumo: 3 × (10 × (60 − N)) / 100 = 1 → N ≈ 56,7%. É o erro em regime
típico do controle só proporcional; seria resolvido com um termo integral (PI), fora do escopo.

**E por que a histerese oscila?**
Por definição: ela liga abaixo de 55 e desliga acima de 65, então o nível passeia
entre esses valores. Em troca, a bomba não fica ligando e desligando a cada segundo.

**Como o histórico não duplica?**
Chave primária `(sessao, ciclo)` + `INSERT OR IGNORE`. Teste:
`test_nao_duplica_ao_atualizar_a_tela`.

**O que acontece se a planta reiniciar?**
A sessão muda. O controlador detecta (`estado.getSessao() != aq.sessao()`),
zera o estado e recomeça os ids. No histórico, aparece uma sessão nova no seletor.

**Por que o limite de obsolescência é 10 s e não 5?**
Precisa ser diferente do timeout da planta (5 ciclos), porque mede outra coisa:
o prazo da tela para avisar o operador, não o da planta para desligar.

**O que a cobertura não mostra?**
Que o resultado está certo. Por isso cada teste confere valores esperados, e
há casos de fronteira. As lacunas estão listadas no README (ex.: o código 4 de
"aquisição antiga" não é exercitado por teste automático; o `main` é testado só
pelos testes de integração).
