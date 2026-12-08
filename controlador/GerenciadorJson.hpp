#pragma once
#include <filesystem>
#include "vendor/nlohmann/json.hpp" //a lib dos json

class GerenciadorJson{
    public:
    static nlohmann::json ler(const std::filesystem::path& caminho);
    static void gravarAtomico(const std::filesystem::path& caminho, const nlohmann::json& documento);
};