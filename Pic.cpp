#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <algorithm>
typedef unsigned char uint8_t;
typedef unsigned int uint32_t;
std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (std::string::npos == first) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}
std::vector<std::string> split(const std::string& s, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(s);
    while (std::getline(tokenStream, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}
int stringToInt(const std::string& str) {
    std::stringstream ss(str);
    int val = 0;
    ss >> val;
    return val;
}
int hexToInt(const std::string& hexStr) {
    std::stringstream ss;
    ss << std::hex << hexStr;
    int val = 0;
    ss >> val;
    return val;
}
bool hexToRgb(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b) {
    if (hex.length() != 7 || hex[0] != '#') return false;
    for (size_t i = 1; i < 7; ++i) {
        if (!isxdigit(hex[i])) return false;
    }
    r = hexToInt(hex.substr(1, 2));
    g = hexToInt(hex.substr(3, 2));
    b = hexToInt(hex.substr(5, 2));
    return true;
}
unsigned long crc_table[256];
void make_crc_table() {
    for (unsigned long n = 0; n < 256; n++) {
        unsigned long c = n;
        for (int k = 0; k < 8; k++) {
            if (c & 1) c = 0xedb88320L ^ (c >> 1);
            else c = c >> 1;
        }
        crc_table[n] = c;
    }
}
unsigned long update_crc(unsigned long crc, unsigned char *buf, int len) {
    unsigned long c = crc;
    for (int n = 0; n < len; n++) {
        c = crc_table[(c ^ buf[n]) & 0xff] ^ (c >> 8);
    }
    return c;
}
void write_uint32(std::ofstream& file, unsigned int value) {
    file.put((value >> 24) & 0xFF);
    file.put((value >> 16) & 0xFF);
    file.put((value >> 8) & 0xFF);
    file.put(value & 0xFF);
}
void write_chunk(std::ofstream& file, const char* type, const std::vector<unsigned char>& data) {
    write_uint32(file, data.size());
    file.write(type, 4);
    if (!data.empty()) {
        file.write(reinterpret_cast<const char*>(&data[0]), data.size());
    }
    unsigned long crc = 0xffffffffL;
    crc = update_crc(crc, (unsigned char*)type, 4);
    if (!data.empty()) {
        crc = update_crc(crc, (unsigned char*)&data[0], data.size());
    }
    write_uint32(file, crc ^ 0xffffffffL);
}
bool savePng(const std::string& filename, int width, int height, const std::vector<std::vector<uint32_t> >& matrix) {
    std::ofstream file(filename.c_str(), std::ios::binary);
    if (!file) return false;
    make_crc_table();
    const unsigned char png_sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    file.write(reinterpret_cast<const char*>(png_sig), 8);
    std::vector<unsigned char> ihdr;
    ihdr.push_back((width >> 24) & 0xFF); ihdr.push_back((width >> 16) & 0xFF);
    ihdr.push_back((width >> 8) & 0xFF);  ihdr.push_back(width & 0xFF);
    ihdr.push_back((height >> 24) & 0xFF); ihdr.push_back((height >> 16) & 0xFF);
    ihdr.push_back((height >> 8) & 0xFF);  ihdr.push_back(height & 0xFF);
    ihdr.push_back(8);
    ihdr.push_back(6);
    ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    write_chunk(file, "IHDR", ihdr);
    std::vector<unsigned char> raw_data;
    for (int y = 0; y < height; ++y) {
        raw_data.push_back(0);
        for (int x = 0; x < width; ++x) {
            uint32_t color = matrix[y][x];
            raw_data.push_back((color >> 16) & 0xFF);
            raw_data.push_back((color >> 8) & 0xFF);
            raw_data.push_back(color & 0xFF);
            raw_data.push_back((color >> 24) & 0xFF);
        }
    }
    std::vector<unsigned char> idat;
    idat.push_back(0x78); idat.push_back(0x01);
    int pos = 0;
    while (pos < (int)raw_data.size()) {
        int len = std::min(65535, (int)raw_data.size() - pos);
        bool is_last = (pos + len == (int)raw_data.size());
        idat.push_back(is_last ? 1 : 0);
        idat.push_back(len & 0xFF); idat.push_back((len >> 8) & 0xFF);
        idat.push_back((~len) & 0xFF); idat.push_back(((~len) >> 8) & 0xFF);
        for (int i = 0; i < len; ++i) {
            idat.push_back(raw_data[pos + i]);
        }
        pos += len;
    }
    unsigned int a = 1, b = 0;
    for (size_t i = 0; i < raw_data.size(); ++i) {
        a = (a + raw_data[i]) % 65521;
        b = (b + a) % 65521;
    }
    unsigned int adler = (b << 16) | a;
    idat.push_back((adler >> 24) & 0xFF); idat.push_back((adler >> 16) & 0xFF);
    idat.push_back((adler >> 8) & 0xFF);  idat.push_back(adler & 0xFF);
    write_chunk(file, "IDAT", idat);
    write_chunk(file, "IEND", std::vector<unsigned char>());
    file.close();
    return true;
}
int main(int argc, char* argv[]) {
    if (argc < 6) {
        std::cout << "Usage: pic <filepath> <width> <height> <matrix> <filename.png>" << std::endl;
        return 1;
    }
    std::string filepath = argv[1];
    int width = stringToInt(argv[2]);
    int height = stringToInt(argv[3]);
    std::string lastArg = argv[argc - 1];
    std::string matrixStr = "";
    for (int i = 4; i < argc - 1; ++i) {
        matrixStr += argv[i];
        if (i < argc - 2) matrixStr += " ";
    }
    std::vector<std::vector<std::string> > rows;
    std::vector<std::string> rawRows = split(matrixStr, '}');
    for (size_t i = 0; i < rawRows.size(); ++i) {
        std::string cleanRow = "";
        for (size_t j = 0; j < rawRows[i].length(); ++j) {
            if (rawRows[i][j] != '{') cleanRow += rawRows[i][j]; 
        }
        std::vector<std::string> validColors;
        std::vector<std::string> splitCols = split(cleanRow, ',');
        for (size_t j = 0; j < splitCols.size(); ++j) {
            std::string trimmed = trim(splitCols[j]);
            if (!trimmed.empty()) validColors.push_back(trimmed);
        }
        if (!validColors.empty()) rows.push_back(validColors);
    }
    if ((int)rows.size() != height) { std::cout << "Hight is false ( HIF )" << std::endl; return 1; }
    for (size_t i = 0; i < rows.size(); ++i) {
        if ((int)rows[i].size() != width) { std::cout << "Weight is false ( WIF )" << std::endl; return 1; }
    }
    std::vector<std::vector<uint32_t> > pixels(height, std::vector<uint32_t>(width));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            std::string color = rows[y][x];
            if (color == "#0") {
                // 真正的全透明：Alpha=0，RGB=0（不占任何颜色）
                pixels[y][x] = 0x00000000; 
            } else {
                uint8_t r, g, b;
                if (hexToRgb(color, r, g, b)) {
                    // 正常颜色：Alpha=255
                    pixels[y][x] = 0xFF000000 | (r << 16) | (g << 8) | b;
                } else {
                    std::cout << (x + 1) << "," << (y + 1) << " is false ( PIF )" << std::endl;
                    return 1;
                }
            }
        }
    }
    std::string fullPath = filepath;
    bool hasExtension = (lastArg.find('.') != std::string::npos);
    if (fullPath[fullPath.length() - 1] == '\\' || fullPath[fullPath.length() - 1] == '/') {
        if (hasExtension) fullPath += lastArg;
        else fullPath += "output.png";
    } else {
        if (fullPath.find('.') == std::string::npos) {
            if (hasExtension) fullPath += "." + lastArg;
            else fullPath += ".png";
        }
    }
    if (fullPath.length() > 4) {
        fullPath = fullPath.substr(0, fullPath.length() - 4) + ".png";
    }
    if (savePng(fullPath, width, height, pixels)) {
        std::cout << "Success! Image saved to " << fullPath << std::endl;
    } else {
        std::cout << "Failed to save image." << std::endl;
    }
}
