#pragma once
#include <algorithm>
#include <vector>
#include <string>
#include <cmath>

struct Cvor {
    int id;
    std::string ime;
    double geoduzina;
    double geosirina;
    double nadmorskaV;
    double smogInd;
};

class SarajevoSolver {
public:
    static std::vector<Cvor> getCvorovi() {
        return {
            {1, "Vijecnica", 43.8591, 18.4335, 545.0, 165.0},
            {2, "Marijin Dvor", 43.8553, 18.4083, 535.0, 190.0},
            {3, "Otoka", 43.8486, 18.3664, 515.0, 215.0},
            {4, "Vratnik (Uspon)", 43.8635, 18.4368, 630.0, 110.0},
            {5, "Skenderija", 43.8548, 18.4142, 538.0, 180.0}
        };
    }

    static double getrizikled(double nadmorskaV, double tempC) {
        if (tempC > 2.0) return 0.1;
        double nVFak = (nadmorskaV - 500.0) / 200.0;
        double rizik = 0.5 + nVFak - (tempC * 0.1);
        return std::max(0.0, std::min(1.0, rizik));
    }
};