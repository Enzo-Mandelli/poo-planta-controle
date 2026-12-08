#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "Alarmes.hpp"
#include "Telemetria.hpp"

void verificar(bool condicao, const char* mensagem){
    if(!condicao){
        throw std::runtime_error(mensagem);
    }
}

//monta uma aquisicao com nivel e temperatura, sem modo seguro e sem erro de comando
Aquisicao montar(double nivel, double temperatura){
    std::vector<Leitura> leituras;
    leituras.push_back(Leitura("LT-01", "nivel", "%", "operando", nivel));
    leituras.push_back(Leitura("TT-01", "temperatura", "C", "operando", temperatura));
    return Aquisicao(1, "s1", 1, "2026-10-21T18:00:00Z", leituras, Atuacao(0, 0), 0,
                     std::nullopt, std::nullopt);
}

//procura um codigo na lista de alarmes
bool tem(const std::vector<Alarme>& alarmes, std::string codigo){
    for(const Alarme& a : alarmes){
        if(a.codigo == codigo) return true;
    }
    return false;
}

int main(){
    try{
        AvaliadorAlarmes avaliador;

        //caso 1 (comum): valores normais nao geram alarme
        verificar(avaliador.avaliar(montar(60, 40)).empty(), "nivel 60 e temperatura 40 nao tem alarme");

        //caso 2 (fronteira): exatamente no limite NAO dispara, um pouco alem dispara
        verificar(!tem(avaliador.avaliar(montar(20.0, 40)), "NIVEL_BAIXO"), "nivel 20.0 nao e abaixo de 20");
        verificar(tem(avaliador.avaliar(montar(19.9, 40)), "NIVEL_BAIXO"), "nivel 19.9 dispara NIVEL_BAIXO");
        verificar(!tem(avaliador.avaliar(montar(90.0, 40)), "NIVEL_ALTO"), "nivel 90.0 nao e acima de 90");
        verificar(tem(avaliador.avaliar(montar(90.1, 40)), "NIVEL_ALTO"), "nivel 90.1 dispara NIVEL_ALTO");
        verificar(!tem(avaliador.avaliar(montar(60, 50.0)), "TEMPERATURA_ALTA"), "temperatura 50.0 nao dispara");
        verificar(tem(avaliador.avaliar(montar(60, 50.1)), "TEMPERATURA_ALTA"), "temperatura 50.1 dispara");

        //caso 3 (falha): sensor em falha gera SENSOR_FALHA e nao gera alarme de limite
        std::vector<Leitura> comFalha;
        comFalha.push_back(Leitura("LT-01", "nivel", "%", "falha", std::nullopt));
        comFalha.push_back(Leitura("TT-01", "temperatura", "C", "operando", 40.0));
        Aquisicao falha(1, "s1", 1, "2026-10-21T18:00:00Z", comFalha, Atuacao(0, 0), 0,
                        std::nullopt, std::nullopt);
        std::vector<Alarme> alarmesFalha = avaliador.avaliar(falha);
        verificar(tem(alarmesFalha, "SENSOR_FALHA"), "sensor em falha dispara SENSOR_FALHA");
        verificar(!tem(alarmesFalha, "NIVEL_BAIXO"), "sensor em falha nao vira NIVEL_BAIXO");

        //caso 4 (comum): modo seguro e comando rejeitado viram alarme de aviso
        std::vector<Leitura> normais;
        normais.push_back(Leitura("LT-01", "nivel", "%", "operando", 60.0));
        normais.push_back(Leitura("TT-01", "temperatura", "C", "operando", 40.0));
        Aquisicao segura(1, "s1", 1, "2026-10-21T18:00:00Z", normais, Atuacao(0, 0), 0,
                         std::string("id repetido"), std::string("comando_invalido"));
        std::vector<Alarme> alarmesSeguro = avaliador.avaliar(segura);
        verificar(tem(alarmesSeguro, "MODO_SEGURO"), "motivo_seguro dispara MODO_SEGURO");
        verificar(tem(alarmesSeguro, "COMANDO_REJEITADO"), "erro_comando dispara COMANDO_REJEITADO");

        //caso 5 (comum): a telemetria leva os alarmes e grava null no sensor em falha
        nlohmann::json t = Telemetria::montar(falha, alarmesFalha);
        verificar(t["leituras"][0]["valor"].is_null(), "sensor em falha vira null na telemetria");
        verificar(t["alarmes"].size() == alarmesFalha.size(), "telemetria leva todos os alarmes");
        verificar(t["motivo_seguro"].is_null(), "sem modo seguro vira null");

        std::cout << "OK: alarmes nas fronteiras, falha de sensor, modo seguro e telemetria\n";
        return 0;
    }catch(const std::exception& erro){
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
