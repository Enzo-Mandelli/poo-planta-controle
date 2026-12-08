#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "Comando.hpp"
#include "Estado.hpp"

void verificar(bool condicao, const char* mensagem){
    if(!condicao){
        throw std::runtime_error(mensagem);
    }
}

//aquisicao de uma sessao/ciclo com o ultimo_comando que a planta confirmou
Aquisicao montar(std::string sessao, long ciclo, long ultimoComando){
    std::vector<Leitura> leituras;
    leituras.push_back(Leitura("LT-01", "nivel", "%", "operando", 50.0));
    leituras.push_back(Leitura("TT-01", "temperatura", "C", "operando", 30.0));
    return Aquisicao(1, sessao, ciclo, "2026-10-21T18:00:00Z", leituras, Atuacao(0, 0), ultimoComando,
                     std::nullopt, std::nullopt);
}

int main(){
    try{
        //caso 1 (fronteira): confirmacao pelo id -> 3 nao confirma o 4, 4 confirma, 5 tambem
        Comando c("s1", 4, Atuacao(30, 70));
        verificar(!c.confirmadoPor(montar("s1", 10, 3)), "ultimo_comando 3 nao confirma o id 4");
        verificar(c.confirmadoPor(montar("s1", 10, 4)), "ultimo_comando 4 confirma o id 4");
        verificar(c.confirmadoPor(montar("s1", 10, 5)), "ultimo_comando 5 tambem confirma o id 4");
        verificar(!c.confirmadoPor(montar("s2", 10, 9)), "outra sessao nunca confirma");

        //caso 2 (comum): o json do comando segue o contrato
        nlohmann::json j = c.paraJson();
        verificar(j["versao"] == 1 && j["sessao"] == "s1" && j["id"] == 4, "envelope do comando");
        verificar(j["atuadores"]["bomba"] == 30.0 && j["atuadores"]["aquecedor"] == 70.0, "atuadores do comando");

        //caso 3 (falha): nao repete ciclo
        EstadoControlador e("s1", 5, 5);
        verificar(e.jaProcessou(montar("s1", 5, 5)), "ciclo 5 ja foi processado");
        verificar(!e.jaProcessou(montar("s1", 6, 5)), "ciclo 6 e novo");
        verificar(e.ehAntiga(montar("s1", 4, 5)), "ciclo 4 depois do 5 e antigo");
        verificar(!e.ehAntiga(montar("s1", 6, 5)), "ciclo 6 nao e antigo");

        //caso 4 (comum): proximo id maior que o emitido e que o confirmado
        verificar(e.proximoId(montar("s1", 6, 5)) == 6, "depois do 5 vem o 6");
        verificar(e.proximoId(montar("s1", 6, 8)) == 9, "se a planta ja aceitou o 8, o proximo e 9");

        //caso 5 (comum): sessao nova recomeca a contagem
        EstadoControlador velho("s1", 9, 9);
        velho.reiniciar("s2");
        verificar(velho.getUltimoCiclo() == 0, "sessao nova zera o ciclo");
        verificar(velho.proximoId(montar("s2", 1, 0)) == 1, "sessao nova recomeca no id 1");
        verificar(!velho.jaProcessou(montar("s2", 1, 0)), "ciclo 1 da sessao nova nao foi processado");

        //caso 6 (falha): repositorio com arquivo corrompido devolve estado vazio, sem excecao
        std::filesystem::path pasta = std::filesystem::temp_directory_path() / "autorais_comando_teste";
        std::filesystem::create_directories(pasta);
        std::filesystem::path arq = pasta / "controlador_estado.json";
        {
            std::ofstream f(arq);
            f << "{";
        }
        RepositorioEstado repo(arq);
        EstadoControlador vazio = repo.carregar();
        verificar(vazio.getSessao() == "" && vazio.getUltimoIdEmitido() == 0, "arquivo corrompido vira estado vazio");

        //caso 7 (comum): salvar e carregar devolve o mesmo estado
        repo.salvar(EstadoControlador("s1", 7, 3));
        EstadoControlador lido = repo.carregar();
        verificar(lido.getSessao() == "s1" && lido.getUltimoCiclo() == 7 && lido.getUltimoIdEmitido() == 3,
                  "salvar e carregar preserva o estado");
        std::filesystem::remove_all(pasta);

        std::cout << "OK: Comando confirma pelo id; Estado nao repete ciclo, detecta antigo e reinicia sessao\n";
        return 0;
    }catch(const std::exception& erro){
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
