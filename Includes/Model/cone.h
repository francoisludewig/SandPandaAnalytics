#ifndef CONE_H
#define CONE_H

#include "solid.h"
#include<cstdio>
#include <istream>
#include <math.h>
#include <algorithm>

class Cone : Solid
{
public:
    Cone();
    void ReadFromFile(FILE *ft) override;
    bool readFromStream(std::istream& in) override;
    void Display() override;
    [[nodiscard]] double getMin() const { return this->z[0] - h/2;}
    [[nodiscard]] double getMax() const { return this->z[0] + h/2;}
    [[nodiscard]] double getSection() const { return r0*r0*M_PI;}
    // Dimensions (r0 en bas, r1 en haut) et position du centre à l'image k
    [[nodiscard]] double getR0() const { return r0; }
    [[nodiscard]] double getR1() const { return r1; }
    [[nodiscard]] double getH() const { return h; }
    [[nodiscard]] double getXAt(int k) const { return x.empty() ? 0 : x[std::min<std::size_t>(k, x.size()-1)]; }
    [[nodiscard]] double getYAt(int k) const { return y.empty() ? 0 : y[std::min<std::size_t>(k, y.size()-1)]; }
    [[nodiscard]] double getZAt(int k) const { return z.empty() ? 0 : z[std::min<std::size_t>(k, z.size()-1)]; }

private:
    double r0,r1,h,dr;
    int inte;
};

#endif // CONE_H
