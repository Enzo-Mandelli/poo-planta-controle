#include "Leitura.hpp"
#include <stdexcept>
#include <cmath>
using namespace std;

Leitura :: Leitura(string tag, string tipo, string unidade, string status, optional<double> valor){
    //checa primeiro dps faz
    if(tag.empty()){
        throw invalid_argument("tag nao pode ser vazia");
    }else if(status == "operando"){
        //operando: o valor tem que existir e estar entre 0 e 100
        if(!valor.has_value()){
            throw invalid_argument("leitura operando precisa de valor");
        }else if(!isfinite(*valor) || *valor < 0 || *valor > 100){
            throw invalid_argument("valor deve ser finito entre 0 e 100");
        }
    }else if(status == "falha"){
        //falha: o valor tem que estar vazio (null no json)
        if(valor.has_value()){
            throw invalid_argument("leitura em falha nao pode ter valor");
        }
    }else{
        throw invalid_argument("status deve ser operando ou falha");
    }
    //passou por tudo: guarda
    tag_ = tag;
    tipo_ = tipo;
    unidade_ = unidade;
    status_ = status;
    valor_ = valor;
}

string Leitura :: tag()const{
    return tag_;
}

string Leitura :: tipo()const{
    return tipo_;
}

string Leitura :: unidade()const{
    return unidade_;
}

string Leitura :: status()const{
    return status_;
}

optional<double> Leitura :: valor()const{
    return valor_;
}

bool Leitura :: operando()const{
    return status_ == "operando";
}
