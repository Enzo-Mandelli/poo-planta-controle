#include "Comando.hpp"

//atuacao precisa ir na lista de inicializacao porque Atuacao nao pode nascer vazia
Comando :: Comando(std::string sessao, long id, Atuacao atuacao) : atuacao(atuacao){
    this->sessao = sessao;
    this->id = id;
}

std::string Comando :: getSessao() const{ return sessao; }
long Comando :: getId() const{ return id; }
Atuacao Comando :: getAtuacao() const{ return atuacao; }

//formato da secao 3 do CONTRATO
nlohmann::json Comando :: paraJson() const{
    nlohmann::json j;
    j["versao"] = 1;
    j["sessao"] = sessao;
    j["id"] = id;
    j["atuadores"]["bomba"] = atuacao.bomba();
    j["atuadores"]["aquecedor"] = atuacao.aquecedor();
    return j;
}

//confirmado = mesma sessao E a planta diz que ja aceitou um id igual ou maior
//(gravar o arquivo NAO prova nada: so a planta devolvendo o id confirma)
bool Comando :: confirmadoPor(const Aquisicao& aq) const{
    return aq.sessao() == sessao && aq.ultimoComando() >= id;
}
