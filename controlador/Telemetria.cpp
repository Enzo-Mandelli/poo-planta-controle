#include "Telemetria.hpp"

using json = nlohmann::json;

json Telemetria :: montar(const Aquisicao& aq, const std::vector<Alarme>& alarmes){
    json t; //comeca vazio e vai preenchendo igual um dicionario do python

    //envelope: copia direto
    t["versao"] = aq.versao();
    t["sessao"] = aq.sessao();
    t["ciclo"] = aq.ciclo();
    t["timestamp"] = aq.timestamp();

    //leituras: uma lista, cada leitura vira um objeto json
    t["leituras"] = json::array();
    for(const Leitura& l : aq.leituras()){
        json item;
        item["tag"] = l.tag();
        item["tipo"] = l.tipo();
        item["unidade"] = l.unidade();
        item["status"] = l.status();
        if(l.valor().has_value()){
            item["valor"] = *l.valor();
        }else{
            item["valor"] = nullptr; //sensor em falha: no json vira null
        }
        t["leituras"].push_back(item);
    }

    //atuacao OBSERVADA (o que a planta aplicou, nao o que a gente pediu)
    t["atuadores"]["bomba"] = aq.atuadores().bomba();
    t["atuadores"]["aquecedor"] = aq.atuadores().aquecedor();

    t["ultimo_comando"] = aq.ultimoComando();

    //campos que podem ser null
    if(aq.erroComando().has_value()){
        t["erro_comando"] = *aq.erroComando();
    }else{
        t["erro_comando"] = nullptr;
    }
    if(aq.motivoSeguro().has_value()){
        t["motivo_seguro"] = *aq.motivoSeguro();
    }else{
        t["motivo_seguro"] = nullptr;
    }

    //alarmes: lista, pode ser vazia
    t["alarmes"] = json::array();
    for(const Alarme& a : alarmes){
        json item;
        item["codigo"] = a.codigo;
        item["mensagem"] = a.mensagem;
        item["severidade"] = a.severidade;
        t["alarmes"].push_back(item);
    }

    return t;
}
