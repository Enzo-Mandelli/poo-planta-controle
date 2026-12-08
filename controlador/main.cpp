#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include "Controlador.hpp"

//o main so le os argumentos e chama o Controlador, sem regra de negocio
//(o Makefile nao liga o main nos testes, entao tudo que importa fica nas classes)

void mostrarUso(){
    std::cerr << "uso: controlador --dados DIRETORIO [--uma-vez]\n";
}

int main(int argc, char* argv[]){
    std::string dados = "dados";
    bool umaVez = false;

    //le os argumentos um por um
    for(int i = 1; i < argc; i++){
        std::string arg = argv[i];
        if(arg == "--dados" && i + 1 < argc){
            dados = argv[i + 1];
            i++; //pula o valor que acabou de ler
        }else if(arg == "--uma-vez"){
            umaVez = true;
        }else if(arg == "--ajuda"){
            mostrarUso();
            return 0;
        }else{
            mostrarUso(); //argumento desconhecido
            return 1;
        }
    }

    Controlador controlador(dados);

    if(umaVez){
        return controlador.executarCiclo(); //um ciclo so e sai com o codigo dele
    }

    //modo continuo: roda pra sempre, olhando o planta.json a cada 0,5 s (Ctrl+C pra parar)
    while(true){
        controlador.executarCiclo();
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}
