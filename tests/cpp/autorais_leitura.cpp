#include <iostream>
#include <stdexcept>
#include <cmath>
#include <optional>
#include "Leitura.hpp"

void verificar(bool condicao, const char* mensagem) { // se for falso, o teste para com a mensagem
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

bool recusa(std::string tag, std::string status, std::optional<double> valor){ //pra verificar condições que devem ser erros
    try{
        Leitura x (tag, "nivel", "%", status, valor);
    }catch (const std :: invalid_argument&){
        return true; //deu erro: era o esperado
    }
    return false; //não deu erro
}

int main(){
    try{
        //caso 1: leitura operando guarda tudo
        Leitura ok("LT-01", "nivel", "%", "operando", 48.5);
        verificar(ok.tag() == "LT-01", "tag = LT-01");
        verificar(ok.tipo() == "nivel", "tipo = nivel");
        verificar(ok.unidade() == "%", "unidade = %");
        verificar(ok.valor().has_value(), "leitura operando deve ter valor");
        verificar(*ok.valor() == 48.5, "valor = 48.5");
        verificar(ok.operando(), "status operando");

        //caso 2: sensor em falha, sem valor, é aceito mas não vira medição
        Leitura quebrada("TT-01", "temperatura", "C", "falha", std::nullopt);
        verificar(!quebrada.operando(), "leitura em falha nao esta operando");
        verificar(!quebrada.valor().has_value(), "leitura em falha nao tem valor");

        //caso 3: limites exatos 0 e 100 são aceitos
        verificar(!recusa("LT-01", "operando", 0.0), "valor 0 deve ser aceito");
        verificar(!recusa("LT-01", "operando", 100.0), "valor 100 deve ser aceito");

        //caso 4: combinações inválidas são recusadas
        verificar(recusa("LT-01", "operando", std::nullopt), "operando sem valor deve ser recusada");
        verificar(recusa("LT-01", "falha", 10.0), "falha com valor deve ser recusada");
        verificar(recusa("LT-01", "quebrado", 10.0), "status desconhecido deve ser recusado");
        verificar(recusa("LT-01", "operando", 100.5), "valor acima de 100 deve ser recusado");
        verificar(recusa("LT-01", "operando", -0.1), "valor negativo deve ser recusado");
        verificar(recusa("LT-01", "operando", NAN), "NaN deve ser recusado");
        verificar(recusa("", "operando", 50.0), "tag vazia deve ser recusada");

        std::cout << "OK: Leitura guarda medicao, aceita falha sem valor e recusa combinacoes invalidas\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
