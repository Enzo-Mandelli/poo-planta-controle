#pragma once
#include <filesystem>
#include <memory>
#include "Alarmes.hpp"
#include "Estado.hpp"
#include "Politicas.hpp"

//orquestra um ciclo: le planta.json, valida, decide com a politica, grava o comando e a telemetria
//devolve o codigo de saida da CLI (0 ok, 2 arquivo ausente, 3 arquivo invalido, 4 aquisicao antiga)
class Controlador{
    private:
        std::filesystem::path dados;                   //pasta onde ficam os json
        std::unique_ptr<IPoliticaControle> politica;   //STRATEGY: qualquer politica que siga a interface
        AvaliadorAlarmes avaliador;
        RepositorioEstado repositorio;                 //lembra o ultimo ciclo/id entre execucoes
    public:
        Controlador(std::filesystem::path dados, std::unique_ptr<IPoliticaControle> politica);
        int executarCiclo();
};
