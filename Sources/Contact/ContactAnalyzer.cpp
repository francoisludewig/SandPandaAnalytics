#include "../../Includes/Contact/ContactAnalyzer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <numeric>
#include <sstream>

#include "../../Includes/Configuration/Option.h"
#include "../../Includes/Repository/containerrepository.h"
#include "../../Includes/Repository/sphererepository.h"

namespace fs = std::filesystem;

namespace {
    constexpr int HIST_BINS = 100;        // P(f/<f>) : 0 à 10 par pas de 0,1
    constexpr double HIST_MAX = 10.0;

    // Volume de la sphère (rayon r, centre zc) compris entre les plans z = a et z = b
    double capVolume(double r, double zc, double a, double b) {
        const double u1 = std::max(a, zc - r) - zc;
        const double u2 = std::min(b, zc + r) - zc;
        if (u2 <= u1)
            return 0;
        return M_PI * (r * r * (u2 - u1) - (u2 * u2 * u2 - u1 * u1 * u1) / 3.0);
    }

    // Écrit une valeur, "NaN" si elle n'est pas finie (set datafile missing "NaN")
    void put(FILE* f, double v, bool last = false) {
        if (std::isfinite(v))
            std::fprintf(f, "%.6e", v);
        else
            std::fprintf(f, "NaN");
        std::fputc(last ? '\n' : '\t', f);
    }

    double ratio(double a, double b) { return b != 0 ? a / b : NAN; }

    std::string fmtNum(double v) {
        if (!std::isfinite(v))
            return "NaN";
        char b[32];
        std::snprintf(b, sizeof(b), "%.6e", v);
        return b;
    }

    // p et q d'un tenseur symétrique (compression positive)
    void invariants(const double s[3][3], double& p, double& q) {
        p = (s[0][0] + s[1][1] + s[2][2]) / 3.0;
        double ss = 0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                const double d = s[i][j] - (i == j ? p : 0.0);
                ss += d * d;
            }
        q = std::sqrt(1.5 * ss);
    }

    // Centile (copie triée)
    double percentile(std::vector<double> v, double frac) {
        if (v.empty())
            return NAN;
        const std::size_t i = std::min(v.size() - 1, static_cast<std::size_t>(frac * (v.size() - 1) + 0.5));
        std::nth_element(v.begin(), v.begin() + i, v.end());
        return v[i];
    }
}

// ---------------------------------------------------------------------------
//  Géométrie
// ---------------------------------------------------------------------------

ContainerGeometry::ContainerGeometry(const ContainerRepository& ctr) {
    if (ctr.hasCones()) {
        cone = true;
        const Cone c = ctr.getCone();
        r0 = c.getR0();
        r1 = c.getR1();
        h = c.getH();
        for (int k = 0; k < ctr.getN(); ++k) {
            cx.push_back(c.getXAt(k));
            cy.push_back(c.getYAt(k));
            cz.push_back(c.getZAt(k));
        }
        if (cz.empty()) {
            cx.push_back(c.getXAt(0));
            cy.push_back(c.getYAt(0));
            cz.push_back(c.getZAt(0));
        }
    } else {
        box = ctr.getBoxExtents();
    }
}

double ContainerGeometry::bottom(int k) const {
    if (!cone)
        return box[4];
    return cz[std::min<std::size_t>(k, cz.size() - 1)] - h / 2;
}

double ContainerGeometry::axisX(int k) const {
    return cone ? cx[std::min<std::size_t>(k, cx.size() - 1)] : (box[0] + box[1]) / 2;
}

double ContainerGeometry::axisY(int k) const {
    return cone ? cy[std::min<std::size_t>(k, cy.size() - 1)] : (box[2] + box[3]) / 2;
}

double ContainerGeometry::radius(int k, double z) const {
    const double u = std::clamp((z - bottom(k)) / h, 0.0, 1.0);
    return r0 + (r1 - r0) * u;
}

double ContainerGeometry::section(int k, double z) const {
    if (!cone)
        return (box[1] - box[0]) * (box[3] - box[2]);
    const double r = radius(k, z);
    return M_PI * r * r;
}

double ContainerGeometry::perimeter(int k, double z) const {
    if (!cone)
        return 2 * ((box[1] - box[0]) + (box[3] - box[2]));
    return 2 * M_PI * radius(k, z);
}

double ContainerGeometry::sliceVolume(int k, double z1, double z2) const {
    if (!cone)
        return section(k, z1) * (z2 - z1);
    const double a = radius(k, z1), b = radius(k, z2);
    return M_PI * (z2 - z1) * (a * a + a * b + b * b) / 3.0;   // tronc de cône
}

double ContainerGeometry::lateralArea(int k, double z1, double z2) const {
    if (!cone)
        return perimeter(k, z1) * (z2 - z1);
    const double a = radius(k, z1), b = radius(k, z2);
    return M_PI * (a + b) * std::sqrt((z2 - z1) * (z2 - z1) + (b - a) * (b - a));
}

// ---------------------------------------------------------------------------
//  Analyse
// ---------------------------------------------------------------------------

ContactAnalyzer::ContactAnalyzer(const ContainerRepository& ctr, const SphereRepository& sphr,
                                 const Option& opt, std::string directory)
    : ctr(ctr), sphr(sphr), opt(opt), directory(std::move(directory)), geometry(ctr),
      forceHistogram(HIST_BINS, 0.0) {
    outDir = (fs::path(this->directory) / "Contacts").string();
    params = SimulationParameters::load(this->directory);
    mu = opt.mu >= 0 ? opt.mu : (params.valid ? params.mu : NAN);

    // Table n° SandPanda -> indice, masses et diamètre moyen
    int maxNum = -1;
    double sumD = 0;
    for (const auto& s : sphr) {
        maxNum = std::max(maxNum, s.getNum());
        sumD += 2 * s.getRadius();
        const double r = s.getRadius();
        mass.push_back(opt.rho * 4.0 / 3.0 * M_PI * r * r * r);
    }
    numToIndex.assign(maxNum + 1, -1);
    int i = 0;
    for (const auto& s : sphr) {
        if (s.getNum() >= 0)
            numToIndex[s.getNum()] = i;
        ++i;
    }
    meanDiameter = sphr.getN() > 0 && i > 0 ? sumD / i : 0;
}

int ContactAnalyzer::run() {
    if (sphr.getN() == 0 || meanDiameter <= 0) {
        std::cerr << "Analyse des contacts : aucun fichier grain chargé\n";
        return 0;
    }
    if (!params.valid)
        std::cerr << "Analyse des contacts : Export/data.txt illisible, g = 9.81 m/s² selon -z "
                     "et temps = numéro d'enregistrement\n";
    else if (params.gdir[2] > -0.99)
        std::cerr << "Analyse des contacts : attention, la gravité n'est pas selon -z ; "
                     "les profils supposent un axe vertical z\n";

    std::error_code ec;
    fs::create_directories(fs::path(outDir) / "profiles", ec);
    fs::create_directories(fs::path(outDir) / "gnuplot", ec);
    fs::create_directories(fs::path(outDir) / "figures", ec);

    const std::string globalPath = (fs::path(outDir) / "global.dat").string();
    FILE* global = std::fopen(globalPath.c_str(), "w");
    if (!global) {
        std::cerr << "Cannot open " << globalPath << "\n";
        return 0;
    }
    std::fprintf(global,
        "# SandPandaAnalytics - grandeurs globales des contacts, une ligne par enregistrement\n"
        "# rho = %g kg/m^3, g = %g m/s^2, mu_paroi = %g, d moyen = %g m, dz = %g d\n"
        "# Contraintes en Pa (compression positive) ; forces en N\n"
        "# 1:n 2:t 3:h_surface 4:N_grains 5:N_grain-grain 6:N_paroi_lat 7:N_fond 8:N_couvercle\n"
        "# 9:Z_gg=2Ngg/N 10:Z*(z_i>=2) 11:x_rattlers(z_i<2) 12:<fn>_gg 13:<ft>_gg 14:<ft/fn>_gg\n"
        "# 15:glissants_gg 16:glissants_paroi 17:M_app/M 18:eta=Fz_lat/Fz_parois 19:p 20:q 21:q/p\n"
        "# 22:zeta=(szz-(sxx+syy)/2)/p 23:a_c 24:a_c_z 25:a_n_z 26:frac_fort(fn>\x3c fn>) 27:part_contrainte_fort\n"
        "# 28:mu_eff_paroi=sum(tau_w)/sum(sigma_w) 29:sigma_inf 30:lambda 31:lambda/d 32:K_J(mu_eff) 33:K_J(mu)\n"
        "# 34:ecart_rms_relatif_fit 35:Fz_fond 36:Fz_lat 37:poids_Mg\n"
        "# 38:Fz_lat_tangentiel(frottement) 39:Fz_lat_normal(paroi inclinee) 40:Fz_couvercle\n"
        "# Forces F_z exercées par les parois sur les grains (positives vers le haut)\n",
        opt.rho, params.g, mu, meanDiameter, opt.dz);

    const int lastFile = sphr.getN() - 1;
    const int last = opt.last < 0 ? lastFile : std::min(opt.last, lastFile);
    int analysed = 0;
    for (int k = opt.first; k <= last; k += opt.step) {
        if (analyseFrame(k, global))
            ++analysed;
    }
    std::fclose(global);

    // Ajustement de Janssen du profil moyen (tranches complètes, sauf la plus profonde)
    {
        std::vector<double> d, sz;
        int lastIndex = -1;
        for (int j = 0; j < static_cast<int>(meanProfile.size()); ++j)
            if (meanProfile[j].frames > 0)
                lastIndex = j;
        for (int j = 0; j < lastIndex; ++j) {
            const MeanSlice& m = meanProfile[j];
            if (m.frames == 0 || m.thickness / m.frames < 0.99 * opt.dz * meanDiameter)
                continue;
            const double v = m.szz / m.frames;
            if (std::isfinite(v)) {
                d.push_back(m.depth / m.frames);
                sz.push_back(v);
            }
        }
        meanFit = fitJanssen(d, sz);
    }

    writeMeanProfile();
    writeForceDistribution();
    writeGnuplotScripts();

    std::cout << "Analyse des contacts : " << analysed << " enregistrement(s) analysé(s), résultats dans "
              << outDir << "\n";
    if (opt.plot && analysed > 0) {
        const std::string cmd = "cd \"" + outDir + "\" && gnuplot gnuplot/all.gp";
        if (std::system(cmd.c_str()) != 0)
            std::cerr << "gnuplot a échoué (est-il installé ?) : " << cmd << "\n";
    }
    return analysed;
}

bool ContactAnalyzer::analyseFrame(int k, FILE* global) {
    std::vector<ContactData> contacts;
    if (!ContactReader::read(directory, k, contacts))
        return false;   // pas de fichier de contacts pour cet enregistrement (ex. grain_0)

    const int N = sphr.getN() > 0 ? static_cast<int>(mass.size()) : 0;
    std::vector<const Sphere*> sph;
    sph.reserve(N);
    for (const auto& s : sphr)
        sph.push_back(&s);
    if (sph.empty() || k >= sph.front()->frameCount())
        return false;

    const double g = params.g;
    const double axX = geometry.axisX(k), axY = geometry.axisY(k);
    auto pos = [&](int i, int c) {
        return c == 0 ? sph[i]->get_x_at(k) : (c == 1 ? sph[i]->get_y_at(k) : sph[i]->get_z_at(k));
    };
    auto indexOf = [&](int num) {
        return (num >= 0 && num < static_cast<int>(numToIndex.size())) ? numToIndex[num] : -1;
    };

    // --- Contacts utilisés et coordinence
    struct GG { int a, b; const ContactData* c; };
    struct GW { int a; const ContactData* c; int kind; };   // kind : 0 latéral, 1 fond, 2 couvercle
    std::vector<GG> gg;
    std::vector<GW> gw;
    std::vector<int> z(N, 0);
    for (const auto& c : contacts) {
        if (c.isGrainGrain()) {
            const int a = indexOf(c.numA), b = indexOf(c.numB);
            if (a < 0 || b < 0)
                continue;
            double d2 = 0;
            for (int j = 0; j < 3; ++j)
                d2 += (pos(a, j) - pos(b, j)) * (pos(a, j) - pos(b, j));
            const double reach = 1.5 * (sph[a]->getRadius() + sph[b]->getRadius());
            if (d2 > reach * reach)
                continue;   // contact périodique : ignoré
            gg.push_back({a, b, &c});
            ++z[a];
            ++z[b];
        } else if (c.isGrainWall()) {
            const int a = indexOf(c.numA);
            if (a < 0)
                continue;
            int kind = 0;
            if (std::fabs(c.n[2]) > 0.9)
                kind = c.p[2] < pos(a, 2) ? 1 : 2;
            gw.push_back({a, &c, kind});
            ++z[a];
        }
    }

    // --- Surface libre : 99e centile de z + r des grains en contact
    std::vector<double> tops;
    for (int i = 0; i < N; ++i)
        if (z[i] > 0)
            tops.push_back(pos(i, 2) + sph[i]->getRadius());
    if (tops.empty())
        for (int i = 0; i < N; ++i)
            tops.push_back(pos(i, 2) + sph[i]->getRadius());
    const double hs = percentile(tops, 0.99);
    const double zb = geometry.bottom(k);
    const double dz = opt.dz * meanDiameter;
    if (!(hs > zb) || dz <= 0)
        return false;
    int ns = static_cast<int>(std::ceil((hs - zb) / dz - 1e-9));
    // Une dernière tranche plus mince qu'une demi-épaisseur est fusionnée avec la précédente
    if (ns > 1 && (hs - zb) - (ns - 1) * dz < 0.5 * dz)
        --ns;

    std::vector<Slice> slices(ns);
    for (int j = 0; j < ns; ++j) {
        Slice& s = slices[j];
        s.zHigh = hs - j * dz;
        s.zLow = (j == ns - 1) ? zb : std::max(zb, hs - (j + 1) * dz);
        s.depth = hs - 0.5 * (s.zLow + s.zHigh);
        s.volume = geometry.sliceVolume(k, s.zLow, s.zHigh);
        s.lateralArea = geometry.lateralArea(k, s.zLow, s.zHigh);
        s.section = geometry.section(k, 0.5 * (s.zLow + s.zHigh));
        s.perimeter = geometry.perimeter(k, 0.5 * (s.zLow + s.zHigh));
    }
    auto sliceOf = [&](double zz) {
        if (zz > hs || zz < zb - dz)
            return -1;
        return std::clamp(static_cast<int>((hs - zz) / dz), 0, ns - 1);
    };

    // --- Tenseur de chaque grain (contacts grain-grain), compression positive :
    //     sigma_p = -sum_c f_c (x) (x_c - x_p), f_c force sur le grain p
    std::vector<std::array<double, 9>> grainStress(N, std::array<double, 9>{});
    for (const auto& e : gg) {
        const ContactData& c = *e.c;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                grainStress[e.a][3 * i + j] -= c.f[i] * (c.p[j] - pos(e.a, j));
                grainStress[e.b][3 * i + j] += c.f[i] * (c.p[j] - pos(e.b, j));   // force -F sur B
            }
    }

    double sigmaTotal[3][3]{};
    double totalMass = 0;
    for (int i = 0; i < N; ++i)
        totalMass += mass[i];
    for (int i = 0; i < N; ++i) {
        const double x = pos(i, 0), y = pos(i, 1), zz = pos(i, 2), r = sph[i]->getRadius();
        // Volume de grain par tranche (calottes exactes) et poids au-dessus de chaque tranche
        for (int j = 0; j < ns; ++j) {
            Slice& s = slices[j];
            s.solidVolume += capVolume(r, zz, s.zLow, s.zHigh);
            const double zmid = 0.5 * (s.zLow + s.zHigh);
            const double above = capVolume(r, zz, zmid, zz + r) / (4.0 / 3.0 * M_PI * r * r * r);
            s.weightAbove += mass[i] * g * above;
        }
        const auto& t = grainStress[i];
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
                sigmaTotal[a][b] += t[3 * a + b];
        const int j = sliceOf(zz);
        if (j < 0)
            continue;
        Slice& s = slices[j];
        ++s.grains;
        s.contactSum += z[i];
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
                s.sigma[a][b] += t[3 * a + b];
        // Repère cylindrique du grain
        double ex = x - axX, ey = y - axY;
        const double nr = std::hypot(ex, ey);
        if (nr > 1e-12) { ex /= nr; ey /= nr; } else { ex = 1; ey = 0; }
        const double er[3] = {ex, ey, 0}, et[3] = {-ey, ex, 0}, ez[3] = {0, 0, 1};
        double rr = 0, tt = 0, rz = 0;
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b) {
                const double sab = 0.5 * (t[3 * a + b] + t[3 * b + a]);
                rr += er[a] * sab * er[b];
                tt += et[a] * sab * et[b];
                rz += er[a] * sab * ez[b];
            }
        s.srr += rr;
        s.stt += tt;
        s.srz += rz;
    }

    // --- Parois
    double fzLat = 0, fzBottom = 0, fzTop = 0, fzLatTangential = 0;
    int nLat = 0, nBottom = 0, nTop = 0, wallSlidingAll = 0;
    for (const auto& e : gw) {
        const ContactData& c = *e.c;
        const double fn = c.f[0] * c.n[0] + c.f[1] * c.n[1] + c.f[2] * c.n[2];
        if (!c.stick)
            ++wallSlidingAll;
        if (e.kind == 1) { fzBottom += c.f[2]; ++nBottom; continue; }
        if (e.kind == 2) { fzTop += c.f[2]; ++nTop; continue; }
        fzLat += c.f[2];
        fzLatTangential += c.f[2] - fn * c.n[2];
        ++nLat;
        const int j = sliceOf(c.p[2]);
        if (j < 0)
            continue;
        Slice& s = slices[j];
        ++s.wallContacts;
        if (!c.stick)
            ++s.wallSliding;
        s.wallNormal += std::fabs(fn);
        s.wallShear += c.f[2] - fn * c.n[2];   // composante verticale de la force tangentielle
    }

    // --- Statistiques grain-grain
    double sumFn = 0, sumFt = 0, sumRatio = 0;
    int nRatio = 0, slidingGG = 0;
    double fabric[3][3]{}, chi[3][3]{};
    std::vector<double> fnList;
    fnList.reserve(gg.size());
    std::vector<double> branch;
    branch.reserve(gg.size());
    for (const auto& e : gg) {
        const ContactData& c = *e.c;
        const double fnS = c.f[0] * c.n[0] + c.f[1] * c.n[1] + c.f[2] * c.n[2];
        const double fn = std::fabs(fnS);
        double ft2 = 0;
        for (int i = 0; i < 3; ++i) {
            const double d = c.f[i] - fnS * c.n[i];
            ft2 += d * d;
        }
        const double ft = std::sqrt(ft2);
        sumFn += fn;
        sumFt += ft;
        if (fn > 0) { sumRatio += ft / fn; ++nRatio; }
        if (!c.stick)
            ++slidingGG;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                fabric[i][j] += c.n[i] * c.n[j];
                chi[i][j] += fn * c.n[i] * c.n[j];
            }
        fnList.push_back(fn);
        double l2 = 0;
        for (int i = 0; i < 3; ++i)
            l2 += (pos(e.a, i) - pos(e.b, i)) * (pos(e.a, i) - pos(e.b, i));
        branch.push_back(std::sqrt(l2));
    }
    const int Ngg = static_cast<int>(gg.size());
    const double meanFn = Ngg ? sumFn / Ngg : NAN;

    double aC = NAN, aCz = NAN, aNz = NAN;
    if (Ngg > 0 && sumFn > 0) {
        double ss = 0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                fabric[i][j] /= Ngg;
                chi[i][j] /= sumFn;
                const double phi = 7.5 * (fabric[i][j] - (i == j ? 1.0 / 3.0 : 0.0));
                ss += phi * phi;
            }
        aC = std::sqrt(2.0 / 3.0 * ss);
        aCz = 7.5 * (fabric[2][2] - 1.0 / 3.0);
        aNz = 7.5 * (chi[2][2] - 1.0 / 3.0) - aCz;
    }

    // Réseau fort et distribution des forces
    int strong = 0;
    double strongShare = 0, totalShare = 0;
    for (std::size_t i = 0; i < fnList.size(); ++i) {
        const double w = fnList[i] * branch[i];
        totalShare += w;
        if (fnList[i] > meanFn) { ++strong; strongShare += w; }
        if (meanFn > 0) {
            const double x = fnList[i] / meanFn;
            const int bin = static_cast<int>(x / HIST_MAX * HIST_BINS);
            if (bin < HIST_BINS)
                forceHistogram[bin] += 1;
            forceHistogramTotal += 1;
        }
    }

    // Coordinence
    int rattlers = 0, nonRattlers = 0, zNonRattlers = 0;
    for (int i = 0; i < N; ++i) {
        if (z[i] < 2) ++rattlers;
        else { ++nonRattlers; zNonRattlers += z[i]; }
    }

    // Contrainte globale
    double vTot = 0;
    for (const auto& s : slices)
        vTot += s.volume;
    double sg[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            sg[i][j] = vTot > 0 ? 0.5 * (sigmaTotal[i][j] + sigmaTotal[j][i]) / vTot : NAN;
    double pG, qG;
    invariants(sg, pG, qG);
    const double zeta = ratio(sg[2][2] - 0.5 * (sg[0][0] + sg[1][1]), pG);

    // --- Profil de l'enregistrement
    char name[64];
    std::snprintf(name, sizeof(name), "profile_%d.dat", k);
    const std::string profilePath = (fs::path(outDir) / "profiles" / name).string();
    FILE* pf = std::fopen(profilePath.c_str(), "w");
    std::vector<double> fitDepth, fitSigma;
    double sumTauForce = 0, sumSigmaForce = 0;
    if (pf) {
        std::fprintf(pf,
            "# Profil par tranche, enregistrement %d, t = %g s, surface libre h = %.6e m, fond = %.6e m\n"
            "# Contraintes en Pa (compression positive). Grains : contacts grain-grain (Love-Weber) ;\n"
            "# paroi : contacts avec la paroi latérale (tau_w > 0 : la paroi retient les grains)\n"
            "# 1:profondeur 2:z 3:epaisseur 4:N_grains 5:phi 6:Z 7:s_zz 8:s_rr 9:s_tt 10:s_rz 11:p 12:q\n"
            "# 13:K=s_rr/s_zz 14:s_hydro 15:s_zz/s_hydro 16:N_contacts_paroi 17:sigma_w 18:tau_w\n"
            "# 19:tau_w/sigma_w 20:K_w=sigma_w/s_zz 21:glissants_paroi 22:tau_w/(mu sigma_w)\n",
            k, params.timeOf(k), hs, zb);
    }
    if (meanProfile.size() < slices.size())
        meanProfile.resize(slices.size());
    for (int j = 0; j < ns; ++j) {
        const Slice& s = slices[j];
        const double V = s.volume;
        double st[3][3];
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
                st[a][b] = V > 0 ? 0.5 * (s.sigma[a][b] + s.sigma[b][a]) / V : NAN;
        double p, q;
        if (s.grains == 0)
            for (auto& row : st)
                for (double& v : row)
                    v = NAN;
        if (s.grains == 0)
            p = q = NAN;
        else
            invariants(st, p, q);
        const double szz = st[2][2];
        const double srr = (V > 0 && s.grains) ? s.srr / V : NAN;
        const double stt = (V > 0 && s.grains) ? s.stt / V : NAN;
        const double srz = (V > 0 && s.grains) ? s.srz / V : NAN;
        const double phi = V > 0 ? s.solidVolume / V : NAN;
        const double shydro = s.section > 0 ? s.weightAbove / s.section : NAN;
        const double sigmaW = s.lateralArea > 0 ? s.wallNormal / s.lateralArea : NAN;
        const double tauW = s.lateralArea > 0 ? s.wallShear / s.lateralArea : NAN;
        const double grainsZ = s.grains ? s.contactSum / s.grains : NAN;
        const double slidingW = s.wallContacts ? static_cast<double>(s.wallSliding) / s.wallContacts : NAN;
        if (pf) {
            put(pf, s.depth); put(pf, 0.5 * (s.zLow + s.zHigh)); put(pf, s.zHigh - s.zLow);
            put(pf, s.grains); put(pf, phi); put(pf, grainsZ);
            put(pf, szz); put(pf, srr); put(pf, stt); put(pf, srz); put(pf, p); put(pf, q);
            put(pf, ratio(srr, szz)); put(pf, shydro); put(pf, ratio(szz, shydro));
            put(pf, s.wallContacts); put(pf, sigmaW); put(pf, tauW); put(pf, ratio(tauW, sigmaW));
            put(pf, ratio(sigmaW, szz)); put(pf, slidingW); put(pf, ratio(tauW, mu * sigmaW), true);
        }
        sumTauForce += s.wallShear;
        sumSigmaForce += s.wallNormal;
        // Points de l'ajustement : tranches complètes, sauf celle du fond (effet du fond)
        if (s.grains > 0 && j < ns - 1 && (s.zHigh - s.zLow) > 0.99 * dz && std::isfinite(szz)) {
            fitDepth.push_back(s.depth);
            fitSigma.push_back(szz);
        }
        // Moyenne
        if (s.grains == 0)
            continue;
        MeanSlice& m = meanProfile[j];
        ++m.frames;
        m.depth += s.depth; m.thickness += s.zHigh - s.zLow; m.z += 0.5 * (s.zLow + s.zHigh) - zb;
        m.grains += s.grains; m.phi += phi;
        m.szz += szz; m.srr += srr; m.stt += stt; m.srz += srz; m.p += p; m.q += q;
        m.shydro += shydro;
        m.wallContacts += s.wallContacts; m.wallSliding += s.wallSliding;
        m.sigmaW += std::isfinite(sigmaW) ? sigmaW : 0;
        m.tauW += std::isfinite(tauW) ? tauW : 0;
    }
    if (pf)
        std::fclose(pf);

    // --- Ajustement de Janssen : s_zz = s_inf (1 - exp(-profondeur / lambda))
    const FitResult fit = fitJanssen(fitDepth, fitSigma);
    const double muEff = ratio(sumTauForce, sumSigmaForce);
    // lambda = A / (P K mu)  ->  K = A / (P mu lambda), A/P au milieu de l'empilement
    const double zmid = 0.5 * (hs + zb);
    const double aOverP = geometry.section(k, zmid) / geometry.perimeter(k, zmid);
    const double kJ = (std::isfinite(fit.lambda) && muEff > 0) ? aOverP / (muEff * fit.lambda) : NAN;
    const double kJmu = (std::isfinite(fit.lambda) && mu > 0) ? aOverP / (mu * fit.lambda) : NAN;
    analysedFrames.push_back(k);
    fits.push_back(fit);

    // --- Ligne globale
    const double weight = totalMass * g;
    const double fzWalls = fzLat + fzBottom + fzTop;
    put(global, k); put(global, params.timeOf(k)); put(global, hs); put(global, N);
    put(global, Ngg); put(global, nLat); put(global, nBottom); put(global, nTop);
    put(global, N ? 2.0 * Ngg / N : NAN);
    put(global, nonRattlers ? static_cast<double>(zNonRattlers) / nonRattlers : NAN);
    put(global, N ? static_cast<double>(rattlers) / N : NAN);
    put(global, meanFn); put(global, Ngg ? sumFt / Ngg : NAN); put(global, nRatio ? sumRatio / nRatio : NAN);
    put(global, Ngg ? static_cast<double>(slidingGG) / Ngg : NAN);
    put(global, gw.empty() ? NAN : static_cast<double>(wallSlidingAll) / gw.size());
    put(global, ratio(fzBottom, weight)); put(global, ratio(fzLat, fzWalls));
    put(global, pG); put(global, qG); put(global, ratio(qG, pG)); put(global, zeta);
    put(global, aC); put(global, aCz); put(global, aNz);
    put(global, Ngg ? static_cast<double>(strong) / Ngg : NAN); put(global, ratio(strongShare, totalShare));
    put(global, muEff); put(global, fit.sigmaInf); put(global, fit.lambda);
    put(global, ratio(fit.lambda, meanDiameter)); put(global, kJ); put(global, kJmu);
    put(global, fit.relRms); put(global, fzBottom); put(global, fzLat); put(global, weight);
    put(global, fzLatTangential); put(global, fzLat - fzLatTangential); put(global, fzTop, true);
    std::fflush(global);
    return true;
}

ContactAnalyzer::FitResult ContactAnalyzer::fitJanssen(const std::vector<double>& depth,
                                                       const std::vector<double>& sigma) {
    FitResult best;
    if (depth.size() < 3)
        return best;
    const double dmax = *std::max_element(depth.begin(), depth.end());
    if (dmax <= 0)
        return best;
    // Pour lambda donné, s_inf est obtenu par moindres carrés linéaires
    auto evaluate = [&](double lambda, double& sInf) {
        double su = 0, suu = 0;
        for (std::size_t i = 0; i < depth.size(); ++i) {
            const double u = 1 - std::exp(-depth[i] / lambda);
            su += sigma[i] * u;
            suu += u * u;
        }
        sInf = suu > 0 ? su / suu : 0;
        double sse = 0;
        for (std::size_t i = 0; i < depth.size(); ++i) {
            const double r = sigma[i] - sInf * (1 - std::exp(-depth[i] / lambda));
            sse += r * r;
        }
        return sse;
    };
    // Balayage logarithmique puis affinage par section dorée
    const double lmin = 0.01 * dmax, lmax = 1000 * dmax;
    const int samples = 200;
    double bestSse = INFINITY, bestL = lmin;
    for (int i = 0; i <= samples; ++i) {
        const double l = lmin * std::pow(lmax / lmin, static_cast<double>(i) / samples);
        double s;
        const double sse = evaluate(l, s);
        if (sse < bestSse) { bestSse = sse; bestL = l; }
    }
    double a = std::log(bestL) - std::log(lmax / lmin) / samples;
    double b = std::log(bestL) + std::log(lmax / lmin) / samples;
    const double gr = 0.5 * (std::sqrt(5.0) - 1);
    for (int it = 0; it < 60; ++it) {
        const double c = b - gr * (b - a), d = a + gr * (b - a);
        double s;
        if (evaluate(std::exp(c), s) < evaluate(std::exp(d), s)) b = d; else a = c;
    }
    const double lambda = std::exp(0.5 * (a + b));
    double sInf;
    const double sse = evaluate(lambda, sInf);
    double norm = 0;
    for (double v : sigma) norm += v * v;
    best.lambda = lambda;
    best.sigmaInf = sInf;
    best.relRms = norm > 0 ? std::sqrt(sse / norm) : NAN;
    // lambda à la borne : pas de saturation visible (profil quasi hydrostatique)
    if (lambda > 0.99 * lmax)
        best.lambda = best.sigmaInf = NAN;
    return best;
}

void ContactAnalyzer::writeMeanProfile() const {
    const std::string path = (fs::path(outDir) / "profile_mean.dat").string();
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f)
        return;
    std::fprintf(f,
        "# Profil moyen sur %zu enregistrement(s), tranches alignées sur la surface libre\n"
        "# Contraintes en Pa (compression positive) ; ratios calculés à partir des moyennes\n"
        "# 1:profondeur 2:hauteur_au-dessus_du_fond 3:epaisseur 4:N_grains 5:phi 6:s_zz 7:s_rr 8:s_tt 9:s_rz\n"
        "# 10:p 11:q 12:K=s_rr/s_zz 13:s_hydro 14:s_zz/s_hydro 15:N_contacts_paroi 16:sigma_w 17:tau_w\n"
        "# 18:tau_w/sigma_w 19:K_w=sigma_w/s_zz 20:glissants_paroi 21:tau_w/(mu sigma_w) 22:N_enregistrements\n"
        "# Janssen s_zz = s_inf (1 - exp(-profondeur/lambda)) : s_inf = %g Pa, lambda = %g m (%g d), ecart rms relatif = %g\n",
        analysedFrames.size(), meanFit.sigmaInf, meanFit.lambda, meanFit.lambda / meanDiameter, meanFit.relRms);
    for (const auto& m : meanProfile) {
        if (m.frames == 0)
            continue;
        const double n = m.frames;
        const double szz = m.szz / n, srr = m.srr / n, sh = m.shydro / n;
        const double sw = m.sigmaW / n, tw = m.tauW / n;
        put(f, m.depth / n); put(f, m.z / n); put(f, m.thickness / n); put(f, m.grains / n);
        put(f, m.phi / n); put(f, szz); put(f, srr); put(f, m.stt / n); put(f, m.srz / n);
        put(f, m.p / n); put(f, m.q / n); put(f, ratio(srr, szz)); put(f, sh); put(f, ratio(szz, sh));
        put(f, m.wallContacts / n); put(f, sw); put(f, tw); put(f, ratio(tw, sw)); put(f, ratio(sw, szz));
        put(f, m.wallContacts > 0 ? m.wallSliding / m.wallContacts : NAN);
        put(f, ratio(tw, mu * sw)); put(f, n, true);
    }
    std::fclose(f);
}

void ContactAnalyzer::writeForceDistribution() const {
    const std::string path = (fs::path(outDir) / "force_distribution.dat").string();
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f)
        return;
    std::fprintf(f,
        "# Distribution des forces normales grain-grain P(f/<f>), <f> moyenne de chaque enregistrement,\n"
        "# cumulée sur %zu enregistrement(s), %.0f contacts\n"
        "# 1:f/<f> (centre de classe) 2:P (densité normalisée) 3:nombre\n",
        analysedFrames.size(), forceHistogramTotal);
    const double w = HIST_MAX / HIST_BINS;
    for (int i = 0; i < HIST_BINS; ++i) {
        put(f, (i + 0.5) * w);
        put(f, forceHistogramTotal > 0 ? forceHistogram[i] / (forceHistogramTotal * w) : NAN);
        put(f, forceHistogram[i], true);
    }
    std::fclose(f);
}

void ContactAnalyzer::writeGnuplotScripts() const {
    const fs::path gp = fs::path(outDir) / "gnuplot";
    auto open = [&](const char* name) { return std::fopen((gp / name).string().c_str(), "w"); };
    const char* header =
        "# Script généré par SandPandaAnalytics -contacts\n"
        "# Usage : cd <simulation>/Contacts && gnuplot gnuplot/%s\n"
        "set encoding utf8\n"
        "set terminal pngcairo enhanced size 1600,1000 font \"Sans,11\"\n"
        "set datafile missing \"NaN\"\n"
        "set grid\n"
        "set key top right\n";

    // --- Grandeurs globales en fonction du temps
    if (FILE* f = open("global.gp")) {
        std::fprintf(f, header, "global.gp");
        std::fprintf(f,
            "set output \"figures/global.png\"\n"
            "set multiplot layout 2,3 title \"Grandeurs globales des contacts\"\n"
            "set xlabel \"t (s)\"\n"
            "set title \"Report du poids\"\n"
            "set ylabel \"\"\n"
            "plot \"global.dat\" u 2:17 w lp pt 7 ps 0.6 t \"M_{app}/M (fond)\", \\\n"
            "     \"global.dat\" u 2:18 w lp pt 5 ps 0.6 t \"η = F_z paroi / F_z parois\", \\\n"
            "     0 w l lc rgb \"black\" dt 2 notitle\n"
            "set title \"Coordinence\"\n"
            "set y2tics\n"
            "plot \"global.dat\" u 2:9 w lp pt 7 ps 0.6 t \"Z_{gg}\", \"global.dat\" u 2:10 w lp pt 5 ps 0.6 t \"Z*\", \\\n"
            "     \"global.dat\" u 2:11 w lp pt 9 ps 0.6 axes x1y2 t \"x_{rattlers} (axe droit)\"\n"
            "unset y2tics\n"
            "set title \"Glissement\"\n"
            "plot \"global.dat\" u 2:15 w lp pt 7 ps 0.6 t \"glissants grain-grain\", \\\n"
            "     \"global.dat\" u 2:16 w lp pt 5 ps 0.6 t \"glissants paroi\", \\\n"
            "     \"global.dat\" u 2:28 w lp pt 9 ps 0.6 t \"μ_{eff} paroi\"\n"
            "set title \"Anisotropies\"\n"
            "plot \"global.dat\" u 2:21 w lp pt 7 ps 0.6 t \"q/p\", \"global.dat\" u 2:22 w lp pt 5 ps 0.6 t \"ζ\", \\\n"
            "     \"global.dat\" u 2:24 w lp pt 9 ps 0.6 t \"a_c^z\", \"global.dat\" u 2:25 w lp pt 11 ps 0.6 t \"a_n^z\"\n"
            "set title \"Janssen\"\n"
            "set y2tics\n"
            "plot \"global.dat\" u 2:31 w lp pt 7 ps 0.6 t \"λ/d\", \\\n"
            "     \"global.dat\" u 2:32 w lp pt 5 ps 0.6 axes x1y2 t \"K_J (axe droit)\"\n"
            "unset y2tics\n"
            "set title \"Forces\"\n"
            "set ylabel \"N\"\n"
            "plot \"global.dat\" u 2:35 w lp pt 7 ps 0.6 t \"F_z fond\", \"global.dat\" u 2:36 w lp pt 5 ps 0.6 t \"F_z paroi latérale\", \\\n"
            "     \"global.dat\" u 2:37 w l lc rgb \"black\" dt 2 t \"Mg\"\n"
            "unset multiplot\n");
        std::fclose(f);
    }

    // Corps commun aux profils : FILE = fichier, TITLE = titre, MEAN = 1 pour le profil moyen
    // (les colonnes diffèrent entre profile_<n>.dat et profile_mean.dat)
    auto profileBody = [](FILE* f, bool mean, const char* janssen) {
        // colonnes : profondeur, s_zz, s_rr, s_hydro, sigma_w, tau_w, K, K_w, s_zz/s_hydro, tau/sigma, phi
        const int c[] = {1, mean ? 6 : 7, mean ? 7 : 8, mean ? 13 : 14, mean ? 16 : 17, mean ? 17 : 18,
                         mean ? 12 : 13, mean ? 19 : 20, mean ? 14 : 15, mean ? 18 : 19, 5};
        std::fprintf(f,
            "set multiplot layout 1,4 title TITLE\n"
            "set ylabel \"profondeur (m)\"\n"
            "set yrange [*:*] reverse\n"
            "set key bottom right\n"
            "set title \"Contraintes entre les grains\"\n"
            "set xlabel \"Pa\"\n"
            "plot FILE u %d:%d w lp pt 7 ps 0.6 t \"σ_{zz}\", FILE u %d:%d w lp pt 5 ps 0.6 t \"σ_{rr}\", \\\n"
            "     FILE u %d:%d w l lw 2 dt 2 lc rgb \"black\" t \"σ_{hydro}\"%s\n"
            "set title \"Contraintes sur la paroi\"\n"
            "plot FILE u %d:%d w lp pt 7 ps 0.6 t \"σ_w\", FILE u %d:%d w lp pt 5 ps 0.6 t \"τ_w\", \\\n"
            "     0 w l lc rgb \"black\" dt 2 notitle\n"
            "set title \"Rapports\"\n"
            "set xlabel \"\"\n"
            "plot FILE u %d:%d w lp pt 7 ps 0.6 t \"K = σ_{rr}/σ_{zz}\", \\\n"
            "     FILE u %d:%d w lp pt 5 ps 0.6 t \"K_w = σ_w/σ_{zz}\", \\\n"
            "     FILE u %d:%d w lp pt 9 ps 0.6 t \"σ_{zz}/σ_{hydro}\", \\\n"
            "     FILE u %d:%d w lp pt 11 ps 0.6 t \"τ_w/σ_w\", \\\n"
            "     1 w l lc rgb \"black\" dt 2 notitle\n"
            "set title \"Compacité\"\n"
            "plot FILE u %d:%d w lp pt 7 ps 0.6 t \"φ\"\n"
            "unset multiplot\n"
            "set yrange [*:*] noreverse\n",
            c[1], c[0], c[2], c[0], c[3], c[0], janssen,
            c[4], c[0], c[5], c[0],
            c[6], c[0], c[7], c[0], c[8], c[0], c[9], c[0],
            c[10], c[0]);
    };

    // --- Profil moyen (avec l'ajustement de Janssen du profil moyen)
    if (FILE* f = open("profile_mean.gp")) {
        std::fprintf(f, header, "profile_mean.gp");
        std::fprintf(f,
            "FILE = \"profile_mean.dat\"\n"
            "TITLE = \"Profil moyen\"\n"
            "# Ajustement de Janssen du profil moyen (calculé par SandPandaAnalytics)\n"
            "J(d) = SINF * (1 - exp(-d / LAMBDA))\n"
            "SINF = %s; LAMBDA = %s\n"
            "stats FILE u 1 nooutput\n"
            "DMAX = STATS_max\n",
            fmtNum(meanFit.sigmaInf).c_str(), fmtNum(meanFit.lambda).c_str());
        std::fprintf(f,
            "set output \"figures/profile_mean.png\"\n");
        // Représentation paramétrique de la courbe (x = s_zz, y = profondeur)
        profileBody(f, true, std::isfinite(meanFit.lambda)
            ? ", \\\n     sample [0:DMAX] '+' u (J($1)):1 w l lw 2 lc rgb \"red\" "
              "t sprintf(\"Janssen λ = %.3g m\", LAMBDA)"
            : "");
        std::fclose(f);
    }

    // --- Un profil par enregistrement
    if (FILE* f = open("profiles_frames.gp")) {
        std::fprintf(f, header, "profiles_frames.gp");
        std::fprintf(f, "# Ajustements de Janssen par enregistrement (colonnes 29 et 30 de global.dat)\n");
        std::fprintf(f, "array FRAMES[%zu]\narray SINFS[%zu]\narray LAMBDAS[%zu]\n",
                     std::max<std::size_t>(1, analysedFrames.size()),
                     std::max<std::size_t>(1, analysedFrames.size()),
                     std::max<std::size_t>(1, analysedFrames.size()));
        for (std::size_t i = 0; i < analysedFrames.size(); ++i) {
            std::fprintf(f, "FRAMES[%zu] = %d; SINFS[%zu] = ", i + 1, analysedFrames[i], i + 1);
            if (std::isfinite(fits[i].sigmaInf)) std::fprintf(f, "%.6e", fits[i].sigmaInf); else std::fprintf(f, "NaN");
            std::fprintf(f, "; LAMBDAS[%zu] = ", i + 1);
            if (std::isfinite(fits[i].lambda)) std::fprintf(f, "%.6e\n", fits[i].lambda); else std::fprintf(f, "NaN\n");
        }
        std::fprintf(f,
            "J(d) = SINF * (1 - exp(-d / LAMBDA))\n"
            "do for [i = 1:%zu] {\n"
            "    FILE = sprintf(\"profiles/profile_%%d.dat\", FRAMES[i])\n"
            "    TITLE = sprintf(\"Enregistrement %%d\", FRAMES[i])\n"
            "    SINF = SINFS[i]; LAMBDA = LAMBDAS[i]\n"
            "    JTITLE = (LAMBDA == LAMBDA) ? sprintf(\"Janssen λ = %%.3g m\", LAMBDA) : \"\"\n"
            "    set output sprintf(\"figures/profile_%%d.png\", FRAMES[i])\n"
            "    stats FILE u 1 nooutput\n"
            "    DMAX = STATS_max\n",
            analysedFrames.size());
        profileBody(f, false,
            ", \\\n     sample [0:DMAX] '+' u (J($1)):1 w l lw 2 lc rgb \"red\" t JTITLE");
        std::fprintf(f, "}\n");
        std::fclose(f);
    }

    // --- Distribution des forces
    if (FILE* f = open("force_distribution.gp")) {
        std::fprintf(f, header, "force_distribution.gp");
        std::fprintf(f,
            "set terminal pngcairo enhanced size 1000,700 font \"Sans,11\"\n"
            "set output \"figures/force_distribution.png\"\n"
            "set key top right\n"
            "set logscale y\n"
            "set xlabel \"f_n / <f_n>\"\n"
            "set ylabel \"P(f_n / <f_n>)\"\n"
            "set title \"Distribution des forces normales grain-grain\"\n"
            "plot \"force_distribution.dat\" u 1:($2 > 0 ? $2 : NaN) w lp pt 7 ps 0.6 t \"simulation\", \\\n"
            "     exp(-x) w l dt 2 lc rgb \"black\" t \"e^{-f/<f>}\"\n");
        std::fclose(f);
    }

    // --- Tout
    if (FILE* f = open("all.gp")) {
        std::fprintf(f,
            "# Génère toutes les figures dans figures/\n"
            "# Usage : cd <simulation>/Contacts && gnuplot gnuplot/all.gp\n"
            "load \"gnuplot/global.gp\"\n"
            "reset\n"
            "load \"gnuplot/profile_mean.gp\"\n"
            "reset\n"
            "load \"gnuplot/force_distribution.gp\"\n"
            "reset\n"
            "load \"gnuplot/profiles_frames.gp\"\n");
        std::fclose(f);
    }
}
