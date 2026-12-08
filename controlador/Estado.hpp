#pragma once
#include <filesystem>
#include <string>
#include "Aquisicao.hpp"

//o que o controlador precisa lembrar ENTRE uma execucao e outra
//(com --uma-vez cada execucao e um processo novo, entao isso fica salvo em controlador_estado.json)
class EstadoControlador{
    private:
        std::string sessao;      //sessao da planta que estamos acompanhando
        long ultimoCiclo;        //ultimo ciclo que ja processamos
        long ultimoIdEmitido;    //ultimo id de comando que mandamos
    public:
        EstadoControlador(); //estado vazio (nada processado ainda)
        EstadoControlador(std::string sessao, long ultimoCiclo, long ultimoIdEmitido);
        std::string getSessao() const;
        long getUltimoCiclo() const;
        long getUltimoIdEmitido() const;

        bool jaProcessou(const Aquisicao& aq) const;  //mesmo ciclo de novo? -> nao faz nada
        bool ehAntiga(const Aquisicao& aq) const;     //ciclo menor que o ultimo? -> dado velho
        long proximoId(const Aquisicao& aq) const;    //id do proximo comando
        void registrar(long ciclo, long id);          //anota que processou esse ciclo com esse id
        void reiniciar(std::string novaSessao);       //planta reiniciou: esquece tudo da anterior
};

//REPOSITORY: le e grava o estado em arquivo; arquivo ausente ou corrompido vira estado vazio
class RepositorioEstado{
    private:
        std::filesystem::path caminho;
    public:
        RepositorioEstado(std::filesystem::path caminho);
        EstadoControlador carregar() const;
        void salvar(const EstadoControlador& estado) const;
};
