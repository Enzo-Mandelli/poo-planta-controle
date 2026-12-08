#pragma once
#include <filesystem>
#include "Alarmes.hpp"

//orquestra um ciclo: le planta.json, valida, avalia alarmes e grava telemetria.json
//devolve o codigo de saida da CLI (0 ok, 2 arquivo ausente, 3 arquivo invalido)
//na etapa 02 ganha a politica (Strategy) e o comando (Command)
class Controlador{
    private:
        std::filesystem::path dados; //pasta onde ficam os json
        AvaliadorAlarmes avaliador;
    public:
        Controlador(std::filesystem::path dados);
        int executarCiclo();
};
