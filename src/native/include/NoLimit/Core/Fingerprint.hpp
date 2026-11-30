#pragma once
#include <NoLimit/Core/Windows.hpp>
#include <bcrypt.h>
#include <array>
#include <fstream>
#include <filesystem>
#include <vector>
namespace nolimit {
inline std::string sha256(const std::filesystem::path& path) {
    BCRYPT_ALG_HANDLE algorithm{};BCRYPT_HASH_HANDLE hash{};
    const auto checked=[](NTSTATUS s){if(s<0)throw std::runtime_error("SHA256 failed");};
    checked(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0));
    struct Close {BCRYPT_ALG_HANDLE& a;BCRYPT_HASH_HANDLE& h;~Close(){if(h)BCryptDestroyHash(h);if(a)BCryptCloseAlgorithmProvider(a,0);}} close{algorithm,hash};
    DWORD bytes{},size{};checked(BCryptGetProperty(algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof(size),&bytes,0));
    std::vector<UCHAR> object(size);checked(BCryptCreateHash(algorithm,&hash,object.data(),size,nullptr,0,0));
    std::ifstream file(path,std::ios::binary);if(!file)throw std::runtime_error("Cannot fingerprint model");
    std::array<UCHAR,65536> buffer{};
    while(file){file.read(reinterpret_cast<char*>(buffer.data()),buffer.size());const auto count=file.gcount();if(count)checked(BCryptHashData(hash,buffer.data(),static_cast<ULONG>(count),0));}
    if(!file.eof())throw std::runtime_error("Model read failed");
    std::array<UCHAR,32> digest{};checked(BCryptFinishHash(hash,digest.data(),digest.size(),0));
    std::string result;result.reserve(64);constexpr char hex[]="0123456789abcdef";
    for(auto byte:digest){result+=hex[byte>>4];result+=hex[byte&15];}return result;
}
}
