#include <iostream>
#include <stdexcept>
#include <cmath>
#include "Atuacao.hpp"

void verificar(bool condicao, const char* mensagem) { // verdadeiro é pra erro
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}


bool recusa(double b, double a){ //pra verificar condições que devem ser erros
    try{
        Atuacao x (b,a);
    }catch (const std :: invalid_argument&){
        return true; //isso é erro 
    }
    return false; //isso n é erro
}

int main(){
    try{
        //caso 1: tudo certo
        Atuacao ok(40,90);
        verificar(ok.bomba() == 40, "bomba = 40");
        verificar(ok.aquecedor() == 90, "aquecedor = 90");

        //caso 2: valor bomba fora do escopo
        verificar(recusa(101,90), "bomba fora do limite");

        //caso 3: valor aquecedor fora do escopo
        verificar(recusa(1.5,-90), "aquecedor negativo recusado");

        //caso 4: valor invalido
        verificar(recusa(NAN,0), "valor invalido");

        //caso 5: valor exato
        Atuacao nosLimites(0,100);
        verificar(nosLimites.bomba() == 0, "bomba 0");
        verificar(nosLimites.aquecedor() == 100, "aquecedor = 100");
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}