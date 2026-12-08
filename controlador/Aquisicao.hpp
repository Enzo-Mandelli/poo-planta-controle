#pragma once
#include <string>
#include <vector>
#include <optional>
#include "Leitura.hpp"
#include "Atuacao.hpp"

// Fotografia validada de um ciclo da planta (o planta.json virado objeto).
// Só é criada pelo validador; as leituras e a atuação já chegam conferidas
// porque Leitura e Atuacao se protegem sozinhas.
class Aquisicao{
    private:
        int versao_;                                // sempre 1
        std::string sessao_;                        // muda quando a planta reinicia
        long ciclo_;                                // rodada da planta: 1, 2, 3...
        std::string timestamp_;                     // "AAAA-MM-DDTHH:MM:SSZ"
        std::vector<Leitura> leituras_;             // nível e temperatura
        Atuacao atuadores_;                         // o que a planta APLICOU
        long ultimoComando_;                        // último id aceito pela planta
        std::optional<std::string> erroComando_;    // motivo da recusa, ou vazio
        std::optional<std::string> motivoSeguro_;   // por que entrou em modo seguro, ou vazio

        // procura a leitura do tipo pedido; devolve vazio se não achar ou se estiver em falha
        std::optional<double> valorDoTipo(const std::string& tipo) const;

    public:
        Aquisicao(int versao, std::string sessao, long ciclo, std::string timestamp,
                  std::vector<Leitura> leituras, Atuacao atuadores, long ultimoComando,
                  std::optional<std::string> erroComando,
                  std::optional<std::string> motivoSeguro);

        int versao() const;
        std::string sessao() const;
        long ciclo() const;
        std::string timestamp() const;
        std::vector<Leitura> leituras() const;
        Atuacao atuadores() const;
        long ultimoComando() const;
        std::optional<std::string> erroComando() const;
        std::optional<std::string> motivoSeguro() const;

        std::optional<double> nivel() const;        // o nível, ou vazio se o sensor falhou
        std::optional<double> temperatura() const;  // a temperatura, ou vazio se o sensor falhou
};
