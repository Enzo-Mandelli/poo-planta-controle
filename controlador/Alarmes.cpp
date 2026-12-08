#include "Alarmes.hpp"

RegraLimite :: RegraLimite(std::string codigo, std::string tipo, double limite, bool acima,
                           std::string severidade, std::string mensagem){
    this->codigo = codigo;
    this->tipo = tipo;
    this->limite = limite;
    this->acima = acima;
    this->severidade = severidade;
    this->mensagem = mensagem;
}

std::optional<Alarme> RegraLimite :: avaliar(const Aquisicao& aq) const{
    //pega o valor da grandeza dessa regra
    std::optional<double> valor;
    if(tipo == "nivel"){
        valor = aq.nivel();
    }else{
        valor = aq.temperatura();
    }
    if(!valor.has_value()) return std::nullopt; //sensor em falha, nao tem o que comparar

    //fronteira ESTRITA: exatamente no limite nao dispara (20.0 nao e "abaixo de 20")
    bool disparou;
    if(acima){
        disparou = *valor >= limite;
    }else{
        disparou = *valor <= limite;
    }

    if(disparou){
        return Alarme(codigo, mensagem, severidade);
    }
    return std::nullopt;
}

AvaliadorAlarmes :: AvaliadorAlarmes(){
    //                            codigo              tipo           limite      acima? severidade  mensagem
    regras.push_back(RegraLimite("NIVEL_BAIXO",      "nivel",          20,       false, "aviso",   "Nivel abaixo de 20%"));
    regras.push_back(RegraLimite("NIVEL_ALTO",       "nivel",          90,       true,  "critico", "Nivel acima de 90%"));
    regras.push_back(RegraLimite("TEMPERATURA_ALTA", "temperatura",    50       , true,  "critico", "Temperatura acima de 50 C"));
}

std::vector<Alarme> AvaliadorAlarmes :: avaliar(const Aquisicao& aq) const{
    std::vector<Alarme> alarmes;

    //1. regras de limite
    for(const RegraLimite& regra : regras){
        std::optional<Alarme> a = regra.avaliar(aq);
        if(a.has_value()){
            alarmes.push_back(*a);
        }
    }

    //2. algum sensor em falha? (um alarme so, mesmo se os dois falharem)
    for(const Leitura& l : aq.leituras()){
        if(!l.operando()){
            alarmes.push_back(Alarme("SENSOR_FALHA", "Sensor " + l.tag() + " em falha", "critico"));
            break;
        }
    }

    //3. planta entrou em modo seguro?
    if(aq.motivoSeguro()){
        alarmes.push_back(Alarme("MODO_SEGURO", "Planta em modo seguro: " + *aq.motivoSeguro(), "aviso"));
    }

    //4. planta recusou o ultimo comando?
    if(aq.erroComando()){
        alarmes.push_back(Alarme("COMANDO_REJEITADO", "Comando rejeitado: " + *aq.erroComando(), "aviso"));
    }

    return alarmes;
}
