#pragma once
#include<string>
#include<optional>

// No .hpp usamos std:: por extenso: "using namespace std" aqui vazaria
// para todo arquivo que incluir este cabecalho.
class Leitura{
    private:
        std::string tag_;
        std::string tipo_;
        std::string unidade_;
        std::string status_;
        std::optional<double> valor_; // vazio quando o sensor esta em falha (null no json)
    public:
    Leitura(std::string tag, std::string tipo, std::string unidade, std::string status, std::optional<double> valor);
    std::string tag() const;
    std::string tipo() const;
    std::string unidade() const;
    std::string status() const;
    std::optional<double> valor() const;
    bool operando() const;
};
