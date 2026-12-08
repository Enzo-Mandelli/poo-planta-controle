#include "Atuacao.hpp"
#include <stdexcept>
#include <cmath>
Atuacao :: Atuacao(double bomba, double aquecedor){
    if(bomba > 100 || bomba < 0){
        throw std::invalid_argument("bomba deve estar entre 0 e 100");
    }else if(aquecedor > 100 || aquecedor < 0){
        throw std::invalid_argument("aquecedor deve estar entre 0 e 100");
    }else if( !std::isfinite(bomba) || !std::isfinite(aquecedor)){
        throw std::invalid_argument("bomba deve estar entre 0 e 100");
    }else{
        bomba_ = bomba;
        aquecedor_ = aquecedor;
    }
}

double Atuacao :: bomba() const{
    return bomba_;
}

double Atuacao :: aquecedor() const{
    return aquecedor_;
}