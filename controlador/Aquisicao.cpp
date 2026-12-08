#include "Aquisicao.hpp"
#include <stdexcept>

Aquisicao::Aquisicao(int versao, std::string sessao, long ciclo, std::string timestamp,
                     std::vector<Leitura> leituras, Atuacao atuadores, long ultimoComando,
                     std::optional<std::string> erroComando,
                     std::optional<std::string> motivoSeguro)
    : versao_(versao), sessao_(sessao), ciclo_(ciclo), timestamp_(timestamp),
      leituras_(leituras), atuadores_(atuadores), ultimoComando_(ultimoComando),
      erroComando_(erroComando), motivoSeguro_(motivoSeguro)
{
    if (versao != 1)       throw std::invalid_argument("versao deve ser 1");
    if (sessao.empty())    throw std::invalid_argument("sessao vazia");
    if (ciclo <= 0)        throw std::invalid_argument("ciclo deve ser maior que 0");
    if (ultimoComando < 0) throw std::invalid_argument("ultimo_comando negativo");
}

int Aquisicao::versao() const { return versao_; }
std::string Aquisicao::sessao() const { return sessao_; }
long Aquisicao::ciclo() const { return ciclo_; }
std::string Aquisicao::timestamp() const { return timestamp_; }
std::vector<Leitura> Aquisicao::leituras() const { return leituras_; }
Atuacao Aquisicao::atuadores() const { return atuadores_; }
long Aquisicao::ultimoComando() const { return ultimoComando_; }
std::optional<std::string> Aquisicao::erroComando() const { return erroComando_; }
std::optional<std::string> Aquisicao::motivoSeguro() const { return motivoSeguro_; }

// procura a leitura do tipo pedido; sensor em falha nunca vira medição
std::optional<double> Aquisicao::valorDoTipo(const std::string& tipo) const {
    for (const Leitura& l : leituras_) {
        if (l.tipo() == tipo) {
            if (l.operando()) return l.valor();
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<double> Aquisicao::nivel() const { return valorDoTipo("nivel"); }
std::optional<double> Aquisicao::temperatura() const { return valorDoTipo("temperatura"); }
