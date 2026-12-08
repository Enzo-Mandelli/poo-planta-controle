#pragma once
#include <vector>
#include "vendor/nlohmann/json.hpp"
#include "Aquisicao.hpp"
#include "Alarmes.hpp"

//monta o json do telemetria.json: o caminho contrario do Validador (objeto -> json)
//copia os 9 campos da aquisicao e acrescenta a lista de alarmes
class Telemetria{
    public:
        static nlohmann::json montar(const Aquisicao& aq, const std::vector<Alarme>& alarmes);
};
