#pragma once
#include "Aquisicao.hpp"
#include "vendor/nlohmann/json.hpp"

// Único lugar que conhece as regras do contrato para planta.json.
// Recebe o JSON já lido e devolve uma Aquisicao, ou lança ErroContrato dizendo o campo errado.
class Validador {
public:
    static Aquisicao deJson(const nlohmann::json& j);
};
