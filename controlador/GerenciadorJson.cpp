#include "GerenciadorJson.hpp"
#include "ErroArquivo.hpp"
#include "ErroContrato.hpp"
#include <fstream>    // para abrir arquivos
#include <sstream>  


nlohmann::json GerenciadorJson::ler(const std::filesystem::path& caminho) {
    // 1. abrir; se não abrir é erro
    std::ifstream entrada(caminho);
    if (!entrada) {
        throw ErroArquivo("aquisicao indisponivel: " + caminho.string());
    }
    // 2. ler o arquivo inteiro para um texto
    std::stringstream texto;
    texto << entrada.rdbuf();
    // 3. transformar o texto em JSON; se o texto estiver quebrado, é ErroContrato (código 3)
    try {
        return nlohmann::json::parse(texto.str());
    } catch (const nlohmann::json::parse_error& e) {
        throw ErroContrato(std::string("JSON malformado: ") + e.what());
    }
}

// grava num .tmp e depois renomeia por cima (igual ao gravar_json da planta)
void GerenciadorJson::gravarAtomico(const std::filesystem::path& caminho, const nlohmann::json& documento) {
    std::filesystem::path temporario = caminho;
    temporario += ".tmp";
    {
        std::ofstream saida(temporario);
        if (!saida) throw ErroArquivo("nao foi possivel gravar " + temporario.string());
        saida << documento.dump() << '\n';
    }
    std::filesystem::rename(temporario , caminho);
}