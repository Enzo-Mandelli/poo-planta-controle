#include <iostream>
#include <stdexcept>
#include <string>
#include "Validador.hpp"
#include "ErroContrato.hpp"

using json = nlohmann::json;

void verificar(bool condicao, const std::string& mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

// o exemplo da seção 2 do CONTRATO (aquisição válida)
json exemploValido() {
    return json::parse(R"({
      "versao": 1, "sessao": "exemplo-sessao", "ciclo": 12,
      "timestamp": "2026-10-21T18:00:00Z",
      "leituras": [
        {"tag": "LT-01", "tipo": "nivel", "valor": 48.5, "unidade": "%", "status": "operando"},
        {"tag": "TT-01", "tipo": "temperatura", "valor": 26.2, "unidade": "C", "status": "operando"}
      ],
      "atuadores": {"bomba": 0.0, "aquecedor": 0.0},
      "ultimo_comando": 0, "erro_comando": null, "motivo_seguro": "sem_arquivo"
    })");
}

// devolve true se o validador recusar o documento com ErroContrato
bool recusa(const json& documento) {
    try {
        Validador::deJson(documento);
    } catch (const ErroContrato&) {
        return true;
    }
    return false;
}

int main() {
    try {
        //caso 1 (comum): o exemplo do contrato é aceito e vira Aquisicao
        Aquisicao aq = Validador::deJson(exemploValido());
        verificar(aq.ciclo() == 12, "ciclo = 12");
        verificar(*aq.nivel() == 48.5, "nivel = 48.5");
        verificar(*aq.temperatura() == 26.2, "temperatura = 26.2");
        verificar(aq.motivoSeguro() == std::string("sem_arquivo"), "motivo_seguro = sem_arquivo");

        //caso 2 (fronteira): sensor em falha com valor null é aceito, mas nivel() fica vazio
        json falha = exemploValido();
        falha["leituras"][0]["status"] = "falha";
        falha["leituras"][0]["valor"] = nullptr;
        verificar(!Validador::deJson(falha).nivel().has_value(), "falha nao pode virar medicao");

        //caso 3 (falha): documentos que não são objeto
        verificar(recusa(json::array()), "lista [] deve ser recusada");
        verificar(recusa(json()), "null deve ser recusado");
        verificar(recusa(json::object()), "objeto vazio {} deve ser recusado");

        //caso 4 (falha): cada campo com tipo ou valor errado é recusado
        // cada linha: {campo a mudar, valor errado, descrição}
        struct Caso { const char* campo; json valor; const char* descricao; };
        Caso casos[] = {
            {"versao", true, "versao booleana"},
            {"versao", 2, "versao 2"},
            {"ciclo", "3", "ciclo como texto"},
            {"ciclo", 0, "ciclo 0"},
            {"sessao", "", "sessao vazia"},
            {"timestamp", "2026-10-21 18:00:00", "timestamp sem T e Z"},
            {"ultimo_comando", -1, "ultimo_comando negativo"},
            {"motivo_seguro", "faltou_luz", "motivo_seguro desconhecido"},
        };
        for (const Caso& c : casos) {
            json doc = exemploValido();
            doc[c.campo] = c.valor;
            verificar(recusa(doc), std::string(c.descricao) + " deve ser recusado");
        }

        //caso 5 (falha): problemas dentro das leituras e atuadores
        json unidade = exemploValido();
        unidade["leituras"][1]["unidade"] = "F";
        verificar(recusa(unidade), "temperatura em F deve ser recusada");

        json foraDaFaixa = exemploValido();
        foraDaFaixa["leituras"][0]["valor"] = 100.5;
        verificar(recusa(foraDaFaixa), "nivel 100.5 deve ser recusado");

        json semTemperatura = exemploValido();
        semTemperatura["leituras"].erase(1);
        verificar(recusa(semTemperatura), "faltar a temperatura deve ser recusado");

        json atuadorExtra = exemploValido();
        atuadorExtra["atuadores"]["valvula"] = 10;
        verificar(recusa(atuadorExtra), "atuador desconhecido deve ser recusado");

        json bombaTexto = exemploValido();
        bombaTexto["atuadores"]["bomba"] = "50";
        verificar(recusa(bombaTexto), "bomba como texto deve ser recusada");

        json semCampo = exemploValido();
        semCampo.erase("ciclo");
        verificar(recusa(semCampo), "faltar o ciclo deve ser recusado");

        std::cout << "OK: Validador aceita o contrato e recusa tipos, faixas e campos errados\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
