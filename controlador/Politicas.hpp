#pragma once
#include <string>
#include "Aquisicao.hpp"
#include "Atuacao.hpp"

//STRATEGY: a interface que toda politica de controle segue
//o Controlador so conhece essa interface, entao da pra trocar a politica sem mexer nele
class IPoliticaControle{
    public:
        virtual ~IPoliticaControle() = default;                 //destrutor virtual: obrigatorio em classe base com virtual
        virtual Atuacao decidir(const Aquisicao& aq) const = 0;  //"= 0": cada politica TEM que implementar
        virtual std::string nome() const = 0;
};

//politica 1: liga/desliga com histerese
//abaixo da banda liga (100%), acima desliga (0%), dentro da banda mantem o que a planta ta aplicando
class PoliticaLigaDesliga : public IPoliticaControle{
    private:
        double setpointNivel;
        double bandaNivel;   //meia banda: 5 -> liga abaixo de 55, desliga acima de 65
        double setpointTemp;
        double bandaTemp;    //2 -> liga abaixo de 38, desliga acima de 42
    public:
        PoliticaLigaDesliga(double setpointNivel, double bandaNivel, double setpointTemp, double bandaTemp);
        Atuacao decidir(const Aquisicao& aq) const override;
        std::string nome() const override;
};

//politica 2: proporcional
//atuacao = ganho * (setpoint - medida), limitada entre 0 e 100
class PoliticaProporcional : public IPoliticaControle{
    private:
        double setpointNivel;
        double kpNivel;
        double setpointTemp;
        double kpTemp;
    public:
        PoliticaProporcional(double setpointNivel, double kpNivel, double setpointTemp, double kpTemp);
        Atuacao decidir(const Aquisicao& aq) const override;
        std::string nome() const override;
};
