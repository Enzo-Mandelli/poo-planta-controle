#include "Politicas.hpp"

//limita um valor entre minimo e maximo (ex: 200 vira 100, -50 vira 0)
double saturar(double valor, double minimo, double maximo){
    if(valor < minimo) return minimo;
    if(valor > maximo) return maximo;
    return valor;
}

//---------- liga/desliga ----------

PoliticaLigaDesliga :: PoliticaLigaDesliga(double setpointNivel, double bandaNivel, double setpointTemp, double bandaTemp){
    this->setpointNivel = setpointNivel;
    this->bandaNivel = bandaNivel;
    this->setpointTemp = setpointTemp;
    this->bandaTemp = bandaTemp;
}

//decide UM atuador com histerese
//atual = o que a planta ta aplicando agora (pra "manter" dentro da banda)
double histerese(std::optional<double> medida, double setpoint, double banda, double atual){
    if(!medida.has_value()) return 0;               //sensor em falha: desliga por seguranca
    if(*medida < setpoint - banda) return 100;      //abaixo da banda: liga
    if(*medida > setpoint + banda) return 0;      //acima da banda: desliga
    //dentro da banda: mantem o que estava (ligado se > 0)
    if(atual > 0){
        return 100;
    }else{
        return 0;
    }
}

Atuacao PoliticaLigaDesliga :: decidir(const Aquisicao& aq) const{
    double bomba = histerese(aq.nivel(), setpointNivel, bandaNivel, aq.atuadores().bomba());
    double aquecedor = histerese(aq.temperatura(), setpointTemp, bandaTemp, aq.atuadores().aquecedor());
    return Atuacao(bomba, aquecedor);
}

std::string PoliticaLigaDesliga :: nome() const{
    return "histerese";
}

//---------- proporcional ----------

PoliticaProporcional :: PoliticaProporcional(double setpointNivel, double kpNivel, double setpointTemp, double kpTemp){
    this->setpointNivel = setpointNivel;
    this->kpNivel = kpNivel;
    this->setpointTemp = setpointTemp;
    this->kpTemp = kpTemp;
}

//decide UM atuador: ganho * erro, limitado entre 0 e 100
double proporcional(std::optional<double> medida, double setpoint, double kp){
    if(!medida.has_value()) return 0;               //sensor em falha: desliga por seguranca
    double erro = setpoint - *medida;               //quanto falta pra chegar no setpoint
    return saturar(kp*erro, 0, 100);
}

Atuacao PoliticaProporcional :: decidir(const Aquisicao& aq) const{
    double bomba = proporcional(aq.nivel(), setpointNivel, kpNivel);
    double aquecedor = proporcional(aq.temperatura(), setpointTemp, kpTemp);
    return Atuacao(bomba, aquecedor);
}

std::string PoliticaProporcional :: nome() const{
    return "proporcional";
}
