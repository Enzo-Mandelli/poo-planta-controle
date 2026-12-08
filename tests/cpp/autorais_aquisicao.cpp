#include <iostream>
#include <stdexcept>
#include <vector>
#include "Aquisicao.hpp"

void verificar(bool condicao, const char* mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

// as duas leituras do exemplo da seção 2 do CONTRATO
std::vector<Leitura> leiturasNormais() {
    return {Leitura("LT-01", "nivel", "%", "operando", 48.5),
            Leitura("TT-01", "temperatura", "C", "operando", 26.2)};
}

// devolve true se criar a Aquisicao com esses dados der erro
bool recusa(int versao, std::string sessao, long ciclo, long ultimoComando) {
    try {
        Aquisicao x(versao, sessao, ciclo, "2026-10-21T18:00:00Z", leiturasNormais(),
                    Atuacao(0, 0), ultimoComando, std::nullopt, std::nullopt);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

int main() {
    try {
        //caso 1: aquisição normal guarda tudo e acha nível e temperatura
        Aquisicao aq(1, "s1", 12, "2026-10-21T18:00:00Z", leiturasNormais(),
                     Atuacao(0, 0), 0, std::nullopt, std::string("sem_arquivo"));
        verificar(aq.ciclo() == 12, "ciclo = 12");
        verificar(aq.sessao() == "s1", "sessao = s1");
        verificar(aq.nivel().has_value() && *aq.nivel() == 48.5, "nivel = 48.5");
        verificar(aq.temperatura().has_value() && *aq.temperatura() == 26.2, "temperatura = 26.2");
        verificar(aq.motivoSeguro() == std::string("sem_arquivo"), "motivo_seguro = sem_arquivo");
        verificar(!aq.erroComando().has_value(), "erro_comando vazio");

        //caso 2: sensor de nível em falha -> nivel() vazio, temperatura continua
        std::vector<Leitura> comFalha = {
            Leitura("LT-01", "nivel", "%", "falha", std::nullopt),
            Leitura("TT-01", "temperatura", "C", "operando", 26.2)};
        Aquisicao falha(1, "s1", 13, "2026-10-21T18:00:01Z", comFalha,
                        Atuacao(0, 0), 0, std::nullopt, std::nullopt);
        verificar(!falha.nivel().has_value(), "falha nao pode virar medicao de nivel");
        verificar(falha.temperatura().has_value(), "temperatura continua disponivel");

        //caso 3: fronteiras aceitas (ciclo 1, ultimo_comando 0)
        verificar(!recusa(1, "s1", 1, 0), "ciclo 1 e ultimo_comando 0 devem ser aceitos");

        //caso 4: envelope inválido é recusado
        verificar(recusa(2, "s1", 12, 0), "versao 2 deve ser recusada");
        verificar(recusa(1, "", 12, 0), "sessao vazia deve ser recusada");
        verificar(recusa(1, "s1", 0, 0), "ciclo 0 deve ser recusado");
        verificar(recusa(1, "s1", 12, -1), "ultimo_comando negativo deve ser recusado");

        std::cout << "OK: Aquisicao guarda o ciclo, acha nivel/temperatura e recusa envelope invalido\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
