#include "../../Includes/Contact/ContactReader.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace {
    constexpr int TEXT_VALUES = 17;
    constexpr int HEADER_SIZE = 16;
    constexpr int RECORD_SIZE = 68;

    fs::path pathOf(const std::string& directory, int n, const char* ext) {
        return fs::path(directory) / "Out" / ("contactD_" + std::to_string(n) + ext);
    }

    bool readWholeFile(const std::string& path, std::string& buffer) {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
            return false;
        file.seekg(0, std::ios::end);
        const std::streamoff size = file.tellg();
        if (size < 0)
            return false;
        buffer.resize(static_cast<std::size_t>(size));
        file.seekg(0, std::ios::beg);
        file.read(buffer.data(), size);
        return true;
    }

    bool nextNumber(const char*& p, const char* end, double& value) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
            ++p;
        if (p >= end)
            return false;
        if (*p == '+')
            ++p;
        const auto r = std::from_chars(p, end, value);
        if (r.ec != std::errc())
            return false;
        p = r.ptr;
        return true;
    }
}

std::string ContactReader::contactFile(const std::string& directory, int n, bool* isBinary) {
    std::error_code ec;
    fs::path p = pathOf(directory, n, ".bin");
    if (fs::exists(p, ec)) {
        if (isBinary) *isBinary = true;
        return p.string();
    }
    p = pathOf(directory, n, ".txt");
    if (fs::exists(p, ec)) {
        if (isBinary) *isBinary = false;
        return p.string();
    }
    return {};
}

bool ContactReader::read(const std::string& directory, int n, std::vector<ContactData>& out) {
    out.clear();
    bool binary = false;
    const std::string path = contactFile(directory, n, &binary);
    if (path.empty())
        return false;
    return binary ? readBinary(path, out) : readText(path, out);
}

bool ContactReader::readText(const std::string& path, std::vector<ContactData>& out) {
    std::string buffer;
    if (!readWholeFile(path, buffer)) {
        std::cerr << "Cannot open " << path << "\n";
        return false;
    }
    const char* p = buffer.data();
    const char* end = p + buffer.size();
    double count = 0;
    if (!nextNumber(p, end, count)) {
        std::cerr << "Contacts : en-tête illisible dans " << path << "\n";
        return false;
    }
    out.reserve(static_cast<std::size_t>(std::max(0.0, count)));
    double v[TEXT_VALUES];
    while (p < end) {
        while (p < end && *p != '\n') ++p;
        if (p < end) ++p;
        if (p >= end) break;
        const char* lineEnd = static_cast<const char*>(std::memchr(p, '\n', end - p));
        if (!lineEnd) lineEnd = end;
        int j = 0;
        const char* q = p;
        while (j < TEXT_VALUES && nextNumber(q, lineEnd, v[j])) ++j;
        if (j == TEXT_VALUES) {
            ContactData c;
            c.type = static_cast<int>(v[0]);
            c.numA = static_cast<int>(v[1]);
            c.numB = static_cast<int>(v[2]);
            c.p[0] = v[3]; c.p[1] = v[4]; c.p[2] = v[5];
            c.delta = v[6];
            c.stick = static_cast<int>(v[7]);
            c.n[0] = v[8];  c.n[1] = v[9];  c.n[2] = v[10];
            c.t[0] = v[11]; c.t[1] = v[12]; c.t[2] = v[13];
            c.f[0] = v[14]; c.f[1] = v[15]; c.f[2] = v[16];
            out.push_back(c);
        }
        p = lineEnd;
    }
    return true;
}

bool ContactReader::readBinary(const std::string& path, std::vector<ContactData>& out) {
    std::string buffer;
    if (!readWholeFile(path, buffer)) {
        std::cerr << "Cannot open " << path << "\n";
        return false;
    }
    if (buffer.size() < HEADER_SIZE || std::memcmp(buffer.data(), "SPCT", 4) != 0) {
        std::cerr << "Contacts : en-tête binaire invalide dans " << path << "\n";
        return false;
    }
    int32_t header[3];
    std::memcpy(header, buffer.data() + 4, sizeof(header));
    const int32_t count = header[1], recordSize = header[2];
    if (count < 0 || recordSize < RECORD_SIZE) {
        std::cerr << "Contacts : format binaire non pris en charge dans " << path << "\n";
        return false;
    }
    const std::size_t n = std::min<std::size_t>(count, (buffer.size() - HEADER_SIZE) / recordSize);
    out.reserve(n);
    const char* p = buffer.data() + HEADER_SIZE;
    for (std::size_t i = 0; i < n; ++i, p += recordSize) {
        int32_t ids[4];
        float v[13];
        std::memcpy(ids, p, sizeof(ids));
        std::memcpy(v, p + sizeof(ids), sizeof(v));
        ContactData c;
        c.type = ids[0]; c.numA = ids[1]; c.numB = ids[2]; c.stick = ids[3];
        c.p[0] = v[0]; c.p[1] = v[1]; c.p[2] = v[2];
        c.delta = v[3];
        c.n[0] = v[4]; c.n[1] = v[5]; c.n[2] = v[6];
        c.t[0] = v[7]; c.t[1] = v[8]; c.t[2] = v[9];
        c.f[0] = v[10]; c.f[1] = v[11]; c.f[2] = v[12];
        out.push_back(c);
    }
    return true;
}

bool ContactReader::writeText(const std::string& path, const std::vector<ContactData>& contacts) {
    FILE* ft = std::fopen(path.c_str(), "w");
    if (!ft)
        return false;
    std::fprintf(ft, "%zu\n", contacts.size());
    for (const auto& c : contacts)
        std::fprintf(ft, "%d\t%d\t%d\t%e\t%e\t%e\t%e\t%d\t%e\t%e\t%e\t%e\t%e\t%e\t%e\t%e\t%e\n",
                     c.type, c.numA, c.numB, c.p[0], c.p[1], c.p[2], c.delta, c.stick,
                     c.n[0], c.n[1], c.n[2], c.t[0], c.t[1], c.t[2], c.f[0], c.f[1], c.f[2]);
    std::fclose(ft);
    return true;
}

bool ContactReader::writeBinary(const std::string& path, const std::vector<ContactData>& contacts) {
    FILE* ft = std::fopen(path.c_str(), "wb");
    if (!ft)
        return false;
    const char magic[4] = {'S', 'P', 'C', 'T'};
    const int32_t header[3] = {1, static_cast<int32_t>(contacts.size()), RECORD_SIZE};
    std::fwrite(magic, 1, 4, ft);
    std::fwrite(header, sizeof(int32_t), 3, ft);
    for (const auto& c : contacts) {
        const int32_t ids[4] = {c.type, c.numA, c.numB, c.stick};
        const float v[13] = {
            static_cast<float>(c.p[0]), static_cast<float>(c.p[1]), static_cast<float>(c.p[2]),
            static_cast<float>(c.delta),
            static_cast<float>(c.n[0]), static_cast<float>(c.n[1]), static_cast<float>(c.n[2]),
            static_cast<float>(c.t[0]), static_cast<float>(c.t[1]), static_cast<float>(c.t[2]),
            static_cast<float>(c.f[0]), static_cast<float>(c.f[1]), static_cast<float>(c.f[2])};
        std::fwrite(ids, sizeof(int32_t), 4, ft);
        std::fwrite(v, sizeof(float), 13, ft);
    }
    std::fclose(ft);
    return true;
}

int ContactReader::convertAll(const std::string& directory, const std::string& mode) {
    const bool toBinary = (mode == "txt2bin");
    if (!toBinary && mode != "bin2txt") {
        std::cerr << "Conversion inconnue : " << mode << " (txt2bin ou bin2txt)\n";
        return 0;
    }
    const fs::path outDir = fs::path(directory) / "Out";
    std::error_code ec;
    int converted = 0;
    for (const auto& entry : fs::directory_iterator(outDir, ec)) {
        const std::string name = entry.path().filename().string();
        const std::string from = toBinary ? ".txt" : ".bin";
        if (name.rfind("contactD_", 0) != 0 || entry.path().extension() != from)
            continue;
        std::vector<ContactData> contacts;
        const bool ok = toBinary ? readText(entry.path().string(), contacts)
                                 : readBinary(entry.path().string(), contacts);
        if (!ok)
            continue;
        fs::path target = entry.path();
        target.replace_extension(toBinary ? ".bin" : ".txt");
        if (toBinary ? writeBinary(target.string(), contacts) : writeText(target.string(), contacts))
            ++converted;
    }
    std::cout << converted << " fichier(s) de contacts converti(s) (" << mode << ")\n";
    return converted;
}

// Export/data.txt : bloc gravité (20 valeurs, la norme g en dernier) puis
// dt TIME Total / Nsp / modelTg en mu1 mu2 k / dts t0 / ...
SimulationParameters SimulationParameters::load(const std::string& directory) {
    SimulationParameters sp;
    std::ifstream file(fs::path(directory) / "Export" / "data.txt");
    if (!file.is_open())
        return sp;
    std::vector<double> v;
    double value;
    while (v.size() < 31 && (file >> value))
        v.push_back(value);
    if (v.size() < 31)
        return sp;
    const double norm = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (norm > 0) {
        sp.gdir[0] = v[0] / norm;
        sp.gdir[1] = v[1] / norm;
        sp.gdir[2] = v[2] / norm;
    }
    sp.g = std::fabs(v[19]) * (norm > 0 ? norm : 1);
    sp.mu = v[26];
    sp.dts = v[29];
    sp.t0 = v[30];
    sp.valid = true;
    return sp;
}
