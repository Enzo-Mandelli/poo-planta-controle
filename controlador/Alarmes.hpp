#pragma once
#include <optional>
#include <string>
#include <vector>
#include "Aquisicao.hpp"

//um alarme ativo, vai pra lista "alarmes" da telemetria
class Alarme{
    public:
        std::string codigo;     //ex: "NIVEL_BAIXO"
        std::string mensagem;   //ex: "Nivel abaixo de 20%"
        std::string severidade; //"aviso" ou "critico"
        Alarme(std::string codigo, std::string mensagem, std::string severidade){
            this->codigo = codigo;
            this->mensagem = mensagem;
            this->severidade = severidade;
        }
};

//uma regra tipo "nivel abaixo de 20"
//as 3 regras de limite so mudam os numeros, entao e uma classe so configurada por parametro
class RegraLimite{
    private:
        std::string codigo;
        std::string tipo;       //"nivel" ou "temperatura"
        double limite;
        bool acima;             //true = dispara ACIMA do limite, false = dispara ABAIXO
        std::string severidade;
        std::string mensagem;
    public:
        RegraLimite(std::string codigo, std::string tipo, double limite, bool acima,
                    std::string severidade, std::string mensagem);
        //devolve o alarme se disparou, vazio se nao disparou (ou se o sensor ta em falha)
        std::optional<Alarme> avaliar(const Aquisicao& aq) const;
};

//roda todas as regras numa aquisicao e devolve a lista de alarmes ativos
class AvaliadorAlarmes{
    private:
        std::vector<RegraLimite> regras;
    public:
        AvaliadorAlarmes(); //ja cria as 3 regras de limite do projeto
        std::vector<Alarme> avaliar(const Aquisicao& aq) const;
};
