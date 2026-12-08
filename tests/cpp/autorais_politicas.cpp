#include <iostream>
#include <stdexcept>
#include <vector>
#include "Politicas.hpp"

void verificar(bool condicao, const char* mensagem){
    if(!condicao){
        throw std::runtime_error(mensagem);
    }
}

//monta uma aquisicao com nivel, temperatura e a atuacao que a planta ta aplicando
Aquisicao montar(double nivel, double temperatura, double bomba, double aquecedor){
    std::vector<Leitura> leituras;
    leituras.push_back(Leitura("LT-01", "nivel", "%", "operando", nivel));
    leituras.push_back(Leitura("TT-01", "temperatura", "C", "operando", temperatura));
    return Aquisicao(1, "s1", 1, "2026-10-21T18:00:00Z", leituras, Atuacao(bomba, aquecedor), 0,
                     std::nullopt, std::nullopt);
}

int main(){
    try{
        //os parametros do projeto (docs/PROJETO.md)
        PoliticaLigaDesliga liga(60, 5, 40, 2);       //nivel 55..65, temperatura 38..42
        PoliticaProporcional prop(60, 10, 40, 10);    //ganho 10

        //caso 1 (comum): liga/desliga abaixo da banda liga, acima desliga
        verificar(liga.decidir(montar(54.9, 30, 0, 0)).bomba() == 100, "nivel 54.9 deve ligar a bomba");
        verificar(liga.decidir(montar(65.1, 30, 100, 0)).bomba() == 0, "nivel 65.1 deve desligar a bomba");
        verificar(liga.decidir(montar(50, 37.9, 0, 0)).aquecedor() == 100, "temperatura 37.9 deve ligar o aquecedor");
        verificar(liga.decidir(montar(50, 42.1, 0, 100)).aquecedor() == 0, "temperatura 42.1 deve desligar o aquecedor");

        //caso 2 (fronteira): dentro da banda MANTEM o que a planta ta aplicando
        verificar(liga.decidir(montar(55.0, 40, 0, 0)).bomba() == 0, "nivel 55.0 com bomba desligada mantem desligada");
        verificar(liga.decidir(montar(55.0, 40, 100, 0)).bomba() == 100, "nivel 55.0 com bomba ligada mantem ligada");
        verificar(liga.decidir(montar(65.0, 40, 100, 0)).bomba() == 100, "nivel 65.0 ainda esta na banda");

        //caso 3 (fronteira): proporcional satura em 0 e 100
        verificar(prop.decidir(montar(40, 40, 0, 0)).bomba() == 100, "nivel 40 pede 200, satura em 100");
        verificar(prop.decidir(montar(70, 40, 0, 0)).bomba() == 0, "nivel 70 pede -100, satura em 0");
        verificar(prop.decidir(montar(60, 40, 0, 0)).bomba() == 0, "no setpoint o erro e zero");

        //caso 4 (comum): a MESMA entrada da decisoes diferentes nas duas politicas
        Aquisicao mesma = montar(58, 39, 0, 0);
        Atuacao a = liga.decidir(mesma);
        Atuacao b = prop.decidir(mesma);
        verificar(a.bomba() == 0 && a.aquecedor() == 0, "liga/desliga mantem 0 e 0 dentro da banda");
        verificar(b.bomba() == 20 && b.aquecedor() == 10, "proporcional pede bomba 20 e aquecedor 10");

        //caso 5 (polimorfismo): as duas usadas pela interface, igual o Controlador faz
        std::vector<const IPoliticaControle*> politicas = {&liga, &prop};
        verificar(politicas[0]->nome() == "histerese", "nome da liga/desliga");
        verificar(politicas[1]->nome() == "proporcional", "nome da proporcional");

        //caso 6 (falha): sensor em falha desliga o atuador (nao inventa medida)
        std::vector<Leitura> comFalha;
        comFalha.push_back(Leitura("LT-01", "nivel", "%", "falha", std::nullopt));
        comFalha.push_back(Leitura("TT-01", "temperatura", "C", "operando", 30.0));
        Aquisicao falha(1, "s1", 1, "2026-10-21T18:00:00Z", comFalha, Atuacao(100, 0), 0, std::nullopt, std::nullopt);
        verificar(liga.decidir(falha).bomba() == 0, "sem nivel a liga/desliga desliga a bomba");
        verificar(prop.decidir(falha).bomba() == 0, "sem nivel a proporcional desliga a bomba");

        std::cout << "OK: politicas liga/desliga e proporcional com bandas, saturacao e falha de sensor\n";
        return 0;
    }catch(const std::exception& erro){
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
