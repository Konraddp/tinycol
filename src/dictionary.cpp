#include <tinycol/dictionary.hpp>
#include <unordered_map>
#include <stdexcept>

namespace tinycol
{

  DictionaryColumn dictionary_encode(const std::vector<std::string> &values)
  {
    DictionaryColumn result;
    result.codes.reserve(values.size());
    std::unordered_map<std::string, uint32_t> value_to_code;
    for (const auto &value : values)
    {
      uint32_t next_code = static_cast<uint32_t>(result.dictionary.size());
      auto [it, inserted] = value_to_code.try_emplace(value, next_code);
      if (inserted)
      {
        result.dictionary.push_back(value);
      }
      result.codes.push_back(it->second);
    }
    return result;
  }

  std::vector<std::string> dictionary_decode(const DictionaryColumn &col)
  {
    std::vector<std::string> result;
    result.reserve(col.codes.size());
    for (uint32_t code : col.codes)
    {
      if (code >= col.dictionary.size())
      {
        throw std::runtime_error("Invalid code in dictionary column");
      }
      result.push_back(col.dictionary[code]);
    }
    return result;
  }

} // namespace tinycol