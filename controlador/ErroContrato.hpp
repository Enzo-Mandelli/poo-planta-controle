#pragma once
#include <stdexcept>
#include <string>
class ErroContrato : public std::runtime_error{
    public:
        explicit ErroContrato(const std:: string& msg) : std::runtime_error(msg){}
};