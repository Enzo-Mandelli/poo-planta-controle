#include "Validador.hpp"
#include "ErroContrato.hpp"
#include <cctype>
#include <stdexcept>

using json = nlohmann::json;

namespace {
// verifica se o campo existe e se é o correto
const json& campo(const json& j, const char* nome) {
    if (!j.contains(nome)) throw ErroContrato(std::string("campo ausente: ") + nome);
    return j.at(nome);
}
//verifica se é inteiro e se o campo é o campo correto
long inteiro(const json& j, const std::string& nome) {
    const json& v = campo(j, nome.c_str());      
    if (!v.is_number_integer()) throw ErroContrato(nome + " deve ser inteiro");  
    return v.get<long>();                        
}
//exato mesmo processo de antes mas pra string
std::string texto(const json& j, const std::string& nome) {
    const json& v = campo(j, nome.c_str());
    if (!v.is_string()) throw ErroContrato(nome + " deve ser texto");
    return v.get<std::string>();
}

//verifica se o texto ta nulo
std::optional<std::string> textoOuNulo(const json& j, const std::string& nome) {
    const json& v = campo(j, nome.c_str());
    if (v.is_null()) return std::nullopt;        // null -> caixinha vazia
    if (!v.is_string()) throw ErroContrato(nome + " deve ser texto ou null");
    return v.get<std::string>();                 // texto -> caixinha com o texto
}

double numero(const json& j, const std::string& nome) {
    const json& v = campo(j, nome.c_str());
    if (!v.is_number()) throw ErroContrato(nome + " deve ser numero");
    return v.get<double>();
}

bool timestampValido(const std::string& t) {
    const std::string molde = "0000-00-00T00:00:00Z";
    if (t.size() != molde.size()) return false;           // tamanho diferente: já está errado
    for (size_t i = 0; i < molde.size(); i++) {           // olha posição por posição
        if (molde[i] == '0') {
            if (!std::isdigit(static_cast<unsigned char>(t[i]))) return false;  // tinha que ser dígito
        } else if (t[i] != molde[i]) {
            return false;                                  // tinha que ser igual ao molde
        }
    }
    return true;
}
//usa tudo antes pra poder fazer uma leitura geral detectando erros
Leitura lerLeitura(const json& l) {
    if (!l.is_object()) throw ErroContrato("cada leitura deve ser objeto");
    std::string tag = texto(l, "tag");
    std::string tipo = texto(l, "tipo");
    std::string unidade = texto(l, "unidade");
    std::string status = texto(l, "status");

    // valor: número ou null (null só faz sentido com status falha; a Leitura confere)
    const json& v = campo(l, "valor");
    std::optional<double> valor;
    if (v.is_null()) {
        valor = std::nullopt;
    } else if (v.is_number()) {
        valor = v.get<double>();
    } else {
        throw ErroContrato("valor de " + tag + " deve ser numero ou null");
    }

    // a combinação tipo + tag + unidade precisa bater com o contrato
    if (tipo == "nivel") {
        if (tag != "LT-01" || unidade != "%") throw ErroContrato("nivel deve ter tag LT-01 e unidade %");
    } else if (tipo == "temperatura") {
        if (tag != "TT-01" || unidade !="C")
            throw ErroContrato("temperatura deve ter tag TT-01 e unidade C");
    } else {
        throw ErroContrato("tipo desconhecido: " + tipo);
    }

    // a Leitura confere status e faixa; o erro dela vira ErroContrato
    try {
        return Leitura(tag, tipo, unidade, status, valor);
    } catch (const std::invalid_argument& e) {
        throw ErroContrato("leitura " + tag + ": " + e.what());
    }
}

} // fim das funções de ajuda

// ---------- a função principal ----------
Aquisicao Validador::deJson(const json& j) {
    if (!j.is_object()) throw ErroContrato("planta.json deve ser um objeto JSON");

    // envelope
    long versao = inteiro(j, "versao");
    if (versao != 1) throw ErroContrato("versao deve ser 1");

    std::string sessao = texto(j, "sessao");
    if (sessao.empty()) throw ErroContrato("sessao vazia");

    long ciclo = inteiro(j, "ciclo");
    if (ciclo <= 0) throw ErroContrato("ciclo deve ser maior que 0");

    std::string timestamp = texto(j, "timestamp");
    if (!timestampValido(timestamp)) throw ErroContrato("timestamp fora do formato AAAA-MM-DDTHH:MM:SSZ");

    // leituras: lista com exatamente um nivel e uma temperatura
    const json& lista = campo(j, "leituras");
    if (!lista.is_array()) throw ErroContrato("leituras deve ser lista");
    std::vector<Leitura> leituras;
    int niveis = 0, temperaturas = 0;
    for (const json& l : lista) {
        Leitura leitura = lerLeitura(l);
        if (leitura.tipo() == "nivel") niveis++;
        if (leitura.tipo() == "temperatura") temperaturas++;
        leituras.push_back(leitura);
    }
    if (niveis != 1 || temperaturas != 1) throw ErroContrato("leituras deve ter um nivel e uma temperatura");

    // atuadores: exatamente bomba e aquecedor
    const json& at = campo(j, "atuadores");
    if (!at.is_object() || at.size() != 2) throw ErroContrato("atuadores deve ter somente bomba e aquecedor");
    double bomba = numero(at, "bomba");
    double aquecedor = numero(at, "aquecedor");

    long ultimoComando = inteiro(j, "ultimo_comando");
    std::optional<std::string> erroComando = textoOuNulo(j, "erro_comando");
    std::optional<std::string> motivoSeguro = textoOuNulo(j, "motivo_seguro");
    if (motivoSeguro.has_value() && *motivoSeguro != "sem_arquivo"
        && *motivoSeguro != "comando_invalido" && *motivoSeguro != "comando_expirado") {
        throw ErroContrato("motivo_seguro desconhecido: " + *motivoSeguro);
    }

    // Atuacao e Aquisicao conferem as próprias regras; o erro delas vira ErroContrato
    try {
        return Aquisicao(static_cast<int>(versao), sessao, ciclo, timestamp, leituras,
                         Atuacao(bomba, aquecedor), ultimoComando, erroComando, motivoSeguro);
    } catch (const std::invalid_argument& e) {
        throw ErroContrato(e.what());
    }
}
