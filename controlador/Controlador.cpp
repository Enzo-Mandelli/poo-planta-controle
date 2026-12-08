#include "Controlador.hpp"
#include "ErroArquivo.hpp"
#include "ErroContrato.hpp"
#include "GerenciadorJson.hpp"
#include "Telemetria.hpp"
#include "Validador.hpp"
#include <iostream>

Controlador :: Controlador(std::filesystem::path dados){
    this->dados = dados;
}

int Controlador :: executarCiclo(){
    try{
        //1. le o arquivo da planta (ErroArquivo se nao existir)
        nlohmann::json bruto = GerenciadorJson::ler(dados / "planta.json");

        //2. valida e vira objeto (ErroContrato se tiver algo errado)
        Aquisicao aq = Validador::deJson(bruto);

        //3. alarmes
        std::vector<Alarme> alarmes = avaliador.avaliar(aq);

        //4. so chega aqui se TUDO deu certo: ai sim grava a telemetria nova
        GerenciadorJson::gravarAtomico(dados / "telemetria.json", Telemetria::montar(aq, alarmes));
        return 0;

    }catch(const ErroArquivo& e){
        std::cerr << "erro: " << e.what() << "\n";
        return 2;
    }catch(const ErroContrato& e){
        std::cerr << "erro: " << e.what() << "\n";
        return 3;
    }
}
