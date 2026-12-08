#include "Controlador.hpp"
#include "Comando.hpp"
#include "ErroArquivo.hpp"
#include "ErroContrato.hpp"
#include "GerenciadorJson.hpp"
#include "Telemetria.hpp"
#include "Validador.hpp"
#include <iostream>

//repositorio e politica vao na lista de inicializacao:
//o repositorio nao tem construtor vazio e o unique_ptr nao pode ser copiado (so movido)
Controlador :: Controlador(std::filesystem::path dados, std::unique_ptr<IPoliticaControle> politica)
    : politica(std::move(politica)), repositorio(dados / "controlador_estado.json"){
    this->dados = dados;
}

int Controlador :: executarCiclo(){
    try{
        //1. le o arquivo da planta (ErroArquivo se nao existir)
        nlohmann::json bruto = GerenciadorJson::ler(dados / "planta.json");

        //2. valida e vira objeto (ErroContrato se tiver algo errado)
        Aquisicao aq = Validador::deJson(bruto);

        //3. o que lembramos da ultima execucao; se a planta reiniciou (sessao nova), esquece tudo
        EstadoControlador estado = repositorio.carregar();
        if(estado.getSessao() != aq.sessao()){
            estado.reiniciar(aq.sessao());
        }

        //4. mesmo ciclo de novo: nao faz nada (nao emite nem renova comando)
        if(estado.jaProcessou(aq)){
            return 0;
        }
        //   ciclo menor que o ultimo: dado antigo, nao vira medicao nova
        if(estado.ehAntiga(aq)){
            std::cerr << "erro: aquisicao antiga (ciclo " << aq.ciclo() << ")\n";
            return 4;
        }

        //5. alarmes
        std::vector<Alarme> alarmes = avaliador.avaliar(aq);

        //6. a politica decide (o Controlador nao sabe qual politica e: Strategy)
        Comando comando(aq.sessao(), estado.proximoId(aq), politica->decidir(aq));

        //7. grava o comando pra planta (no maximo UM por aquisicao nova)
        GerenciadorJson::gravarAtomico(dados / "comando_planta.json", comando.paraJson());

        //8. grava a telemetria; o comando pedido vai num campo SEPARADO da atuacao observada
        nlohmann::json telemetria = Telemetria::montar(aq, alarmes);
        telemetria["comando_solicitado"]["id"] = comando.getId();
        telemetria["comando_solicitado"]["atuadores"]["bomba"] = comando.getAtuacao().bomba();
        telemetria["comando_solicitado"]["atuadores"]["aquecedor"] = comando.getAtuacao().aquecedor();
        telemetria["politica"] = politica->nome();
        GerenciadorJson::gravarAtomico(dados / "telemetria.json", telemetria);

        //9. anota que esse ciclo ja foi processado e salva
        estado.registrar(aq.ciclo(), comando.getId());
        repositorio.salvar(estado);
        return 0;

    }catch(const ErroArquivo& e){
        std::cerr << "erro: " << e.what() << "\n";
        return 2;
    }catch(const ErroContrato& e){
        std::cerr << "erro: " << e.what() << "\n";
        return 3;
    }
}
