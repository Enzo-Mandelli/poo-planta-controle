#pragma once
#include <string>
#include "vendor/nlohmann/json.hpp"
#include "Aquisicao.hpp"
#include "Atuacao.hpp"

//COMMAND: um pedido de atuacao com identidade (sessao + id)
//o id e o que permite saber se a planta aplicou ESSE pedido ou outro
class Comando{
    private:
        std::string sessao;
        long id;
        Atuacao atuacao;   //a atuacao SOLICITADA (diferente da observada na aquisicao)
    public:
        Comando(std::string sessao, long id, Atuacao atuacao);
        std::string getSessao() const;
        long getId() const;
        Atuacao getAtuacao() const;
        nlohmann::json paraJson() const;               //o conteudo do comando_planta.json
        bool confirmadoPor(const Aquisicao& aq) const; //a planta ja aceitou esse pedido?
};
