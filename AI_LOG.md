# Registro de uso de IA da equipe

O código inicial fornecido pelo docente é identificado pelo primeiro commit.
Registre abaixo o uso de IA nas alterações da equipe; se não houve, registre isso.

| Data e ferramenta | Pedido | Aceito | Rejeitado | Justificativa técnica e validação |
|---|---|---|---|---|
| 2026-12-06/07, Claude (claude.ai e Claude Code) | Redigir requisitos, regras de controle, alarmes, tratamento de falhas e UML a partir do enunciado e do contrato; organizar a etapa 00 (fork, remote, `docs/PROJETO.md`) | Setpoints (60% e 40 C), histerese 55–65 / 38–42, ganho proporcional 10, limites de alarme, códigos de saída 0–4, diagrama de classes e padrões Strategy, Command e Repository | Hierarquia de sensores (o enunciado não exige; `Leitura` com campo `tipo` basta) | Equilíbrios conferidos à mão com as equações de `planta/simulador.py` (bomba 33,3% mantém o nível; proporcional estabiliza em ~56,7% e ~35,8 C); `make test ETAPA=00` passou (12 testes da planta). A equipe revisa e precisa saber explicar cada regra |
