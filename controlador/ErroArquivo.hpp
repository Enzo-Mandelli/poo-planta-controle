#pragma once
#include <stdexcept>
#include <string>
class ErroArquivo : public std::runtime_error{
    public:
        explicit ErroArquivo(const std:: string& msg) : std::runtime_error(msg){}
};


