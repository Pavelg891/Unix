#include <iostream>
#include <fstream>
#include <filesystem>
#include <unordered_map>
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>
#include <unistd.h>
#include <openssl/evp.h>

namespace fs = std::filesystem;

static bool sha1_file(const fs::path& p, std::string& out_hex) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) return false;

    if (EVP_DigestInit_ex(ctx, EVP_sha1(), nullptr) != 1) {
        EVP_MD_CTX_free(ctx);
        return false;
    }

    char buf[65536];
    while (in.good()) {
        in.read(buf, sizeof(buf));
        std::streamsize n = in.gcount();
        if (n > 0) {
            if (EVP_DigestUpdate(ctx, buf, (size_t)n) != 1) {
                EVP_MD_CTX_free(ctx);
                return false;
            }
        }
    }

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;
    if (EVP_DigestFinal_ex(ctx, digest, &digest_len) != 1) {
        EVP_MD_CTX_free(ctx);
        return false;
    }
    EVP_MD_CTX_free(ctx);

    static const char* hex = "0123456789abcdef";
    out_hex.clear();
    out_hex.reserve(digest_len * 2);
    for (unsigned int i = 0; i < digest_len; ++i) {
        out_hex.push_back(hex[digest[i] >> 4]);
        out_hex.push_back(hex[digest[i] & 0x0F]);
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: " << argv[0] << " <directory>\n";
        return 1;
    }

    fs::path root = argv[1];
    if (!fs::exists(root) || !fs::is_directory(root)) {
        std::cerr << "not a directory: " << root << "\n";
        return 1;
    }

    std::unordered_map<std::string, std::vector<fs::path>> by_hash;

    try {
        for (auto it = fs::recursive_directory_iterator(
                 root, fs::directory_options::skip_permission_denied);
             it != fs::recursive_directory_iterator(); ++it) {
            const fs::directory_entry& entry = *it;
            std::error_code ec;

            if (!entry.is_regular_file(ec) || ec) continue;
            if (entry.is_symlink(ec) || ec) continue;

            fs::path p = entry.path();
            std::string h;
            if (!sha1_file(p, h)) {
                std::cerr << "cannot read: " << p << "\n";
                continue;
            }
            by_hash[h].push_back(p);
        }
    } catch (const std::exception& e) {
        std::cerr << "walk error: " << e.what() << "\n";
    }

    size_t groups = 0, replaced = 0;

    for (auto& kv : by_hash) {
        auto& vec = kv.second;
        if (vec.size() < 2) continue;
        ++groups;

        std::sort(vec.begin(), vec.end());
        const fs::path& keeper = vec.front();

        for (size_t i = 1; i < vec.size(); ++i) {
            const fs::path& victim = vec[i];
            std::error_code ec;

            fs::path tmp = victim;
            tmp += ".dedup_tmp";

            fs::remove(tmp, ec); ec.clear();

            fs::create_hard_link(keeper, tmp, ec);
            if (ec) {
                std::cerr << "hardlink failed (" << victim << "): "
                          << ec.message() << "\n";
                continue;
            }
            fs::rename(tmp, victim, ec);
            if (ec) {
                std::cerr << "rename failed (" << victim << "): "
                          << ec.message() << "\n";
                fs::remove(tmp, ec);
                continue;
            }
            ++replaced;
        }
    }

    std::cout << "groups: " << groups
              << ", replaced: " << replaced << "\n";
    return 0;
}