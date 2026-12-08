#include "Estado.hpp"
#include "GerenciadorJson.hpp"
#include <algorithm>

//---------- EstadoControlador ----------

EstadoControlador :: EstadoControlador(){
    this->sessao = "";
    this->ultimoCiclo = 0;
    this->ultimoIdEmitido = 0;
}

EstadoControlador :: EstadoControlador(std::string sessao, long ultimoCiclo, long ultimoIdEmitido){
    this->sessao = sessao;
    this->ultimoCiclo = ultimoCiclo;
    this->ultimoIdEmitido = ultimoIdEmitido;
}

std::string EstadoControlador :: getSessao() const{ return sessao; }
long EstadoControlador :: getUltimoCiclo() const{ return ultimoCiclo; }
long EstadoControlador :: getUltimoIdEmitido() const{ return ultimoIdEmitido; }

//mesma sessao e mesmo ciclo = e a mesma fotografia de novo
bool EstadoControlador :: jaProcessou(const Aquisicao& aq) const{
    return aq.sessao() == sessao && aq.ciclo() == ultimoCiclo;
}

//mesma sessao e ciclo MENOR que o ultimo = dado antigo (codigo de saida 4)
bool EstadoControlador :: ehAntiga(const Aquisicao& aq) const{
    return aq.sessao() == sessao && aq.ciclo() < ultimoCiclo;
}

//o proximo id tem que ser maior que o que a gente ja mandou E que o que a planta ja aceitou
//(se o controlador reiniciou e perdeu o estado, o ultimo_comando da planta garante o id certo)
long EstadoControlador :: proximoId(const Aquisicao& aq) const{
    return std::max(ultimoIdEmitido, aq.ultimoComando()) + 1;
}

void EstadoControlador :: registrar(long ciclo, long id){
    this->ultimoCiclo = ciclo;
    this->ultimoIdEmitido = id;
}

void EstadoControlador :: reiniciar(std::string novaSessao){
    this->sessao = novaSessao;
    this->ultimoCiclo = 0;
    this->ultimoIdEmitido = 0;
}

//---------- RepositorioEstado ----------

RepositorioEstado :: RepositorioEstado(std::filesystem::path caminho){
    this->caminho = caminho;
}

EstadoControlador RepositorioEstado :: carregar() const{
    try{
        nlohmann::json j = GerenciadorJson::ler(caminho);
        return EstadoControlador(j.at("sessao").get<std::string>(),
                                 j.at("ultimo_ciclo").get<long>(),
                                 j.at("ultimo_id").get<long>());
    }catch(const std::exception&){
        //arquivo ausente, json quebrado ou campo faltando: comeca vazio
        //(continua seguro: o proximoId usa o ultimo_comando da planta)
        return EstadoControlador();
    }
}

void RepositorioEstado :: salvar(const EstadoControlador& estado) const{
    nlohmann::json j;
    j["sessao"] = estado.getSessao();
    j["ultimo_ciclo"] = estado.getUltimoCiclo();
    j["ultimo_id"] = estado.getUltimoIdEmitido();
    GerenciadorJson::gravarAtomico(caminho, j);
}
