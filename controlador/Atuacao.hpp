#pragma once

class Atuacao{
    private:
        double bomba_;
        double aquecedor_;
    public:
        Atuacao(double bomba, double aquecedor);
        double bomba() const;
        double aquecedor() const;

};