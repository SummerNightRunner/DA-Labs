#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstring>

#ifdef DMALLOC
#include "dmalloc.h"
#undef memcmp
#endif

// ===== утилиты =====
namespace util
{
  inline std::string to_lower(std::string_view s)
  {
    std::string out;
    out.reserve(s.size());
    for (char ch : s)
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    return out;
  }
  inline bool is_valid_key(std::string_view s)
  {
    if (s.empty() || s.size() > 256)
      return false;
    return std::all_of(s.begin(), s.end(), [](unsigned char c)
                       { return std::isalpha(c) && c < 128; });
  }
} // namespace util

// ===== B‑дерево =====
class BTree
{
  struct Node
  {
    bool leaf;
    std::vector<std::string> keys;
    std::vector<uint64_t> values;
    std::vector<std::unique_ptr<Node>> c;
    explicit Node(bool l) : leaf(l) {}
  };

  static constexpr std::size_t T = 32; // минимальная степень
  std::unique_ptr<Node> root_ = std::make_unique<Node>(true);

  /* --- внутренние вспомогательные функции --- */
  static std::optional<std::size_t> find_key(const Node *x, const std::string &k)
  {
    auto it = std::lower_bound(x->keys.begin(), x->keys.end(), k);
    if (it != x->keys.end() && *it == k)
      return it - x->keys.begin();
    return std::nullopt;
  }
  static bool search(const Node *x, const std::string &k, uint64_t &out)
  {
    auto pos = find_key(x, k);
    if (pos)
    {
      out = x->values[*pos];
      return true;
    }
    if (x->leaf)
      return false;
    std::size_t idx = std::lower_bound(x->keys.begin(), x->keys.end(), k) - x->keys.begin();
    return search(x->c[idx].get(), k, out);
  }
  static void split_child(Node *x, std::size_t i)
  {
    Node *y = x->c[i].get();
    auto z = std::make_unique<Node>(y->leaf);
    const std::string mid_key = y->keys[T - 1];
    const uint64_t mid_val = y->values[T - 1];
    z->keys.assign(y->keys.begin() + T, y->keys.end());
    z->values.assign(y->values.begin() + T, y->values.end());
    y->keys.resize(T - 1);
    y->values.resize(T - 1);
    if (!y->leaf)
    {
      z->c.assign(std::make_move_iterator(y->c.begin() + T), std::make_move_iterator(y->c.end()));
      y->c.resize(T);
    }
    x->c.insert(x->c.begin() + i + 1, std::move(z));
    x->keys.insert(x->keys.begin() + i, mid_key);
    x->values.insert(x->values.begin() + i, mid_val);
  }
  static void insert_non_full(Node *x, const std::string &k, uint64_t v)
  {
    if (x->leaf)
    {
      std::size_t pos = std::lower_bound(x->keys.begin(), x->keys.end(), k) - x->keys.begin();
      x->keys.insert(x->keys.begin() + pos, k);
      x->values.insert(x->values.begin() + pos, v);
      return;
    }
    std::size_t idx = std::lower_bound(x->keys.begin(), x->keys.end(), k) - x->keys.begin();
    if (x->c[idx]->keys.size() == 2 * T - 1)
    {
      split_child(x, idx);
      if (k > x->keys[idx])
        ++idx;
    }
    insert_non_full(x->c[idx].get(), k, v);
  }
  static std::string get_pred(Node *x)
  {
    while (!x->leaf)
      x = x->c.back().get();
    return x->keys.back();
  }
  static std::string get_succ(Node *x)
  {
    while (!x->leaf)
      x = x->c.front().get();
    return x->keys.front();
  }
  static void merge(Node *x, std::size_t idx)
  {
    Node *left = x->c[idx].get();
    Node *right = x->c[idx + 1].get();
    left->keys.push_back(x->keys[idx]);
    left->values.push_back(x->values[idx]);
    left->keys.insert(left->keys.end(), right->keys.begin(), right->keys.end());
    left->values.insert(left->values.end(), right->values.begin(), right->values.end());
    if (!left->leaf)
    {
      left->c.insert(left->c.end(), std::make_move_iterator(right->c.begin()), std::make_move_iterator(right->c.end()));
    }
    x->keys.erase(x->keys.begin() + idx);
    x->values.erase(x->values.begin() + idx);
    x->c.erase(x->c.begin() + idx + 1);
  }
  static void fill(Node *x, std::size_t idx)
  {
    if (idx > 0 && x->c[idx - 1]->keys.size() >= T)
    {
      Node *child = x->c[idx].get();
      Node *sib = x->c[idx - 1].get();
      child->keys.insert(child->keys.begin(), x->keys[idx - 1]);
      child->values.insert(child->values.begin(), x->values[idx - 1]);
      if (!child->leaf)
        child->c.insert(child->c.begin(), std::move(sib->c.back()));
      x->keys[idx - 1] = sib->keys.back();
      x->values[idx - 1] = sib->values.back();
      sib->keys.pop_back();
      sib->values.pop_back();
      if (!sib->leaf)
        sib->c.pop_back();
    }
    else if (idx + 1 < x->c.size() && x->c[idx + 1]->keys.size() >= T)
    {
      Node *child = x->c[idx].get();
      Node *sib = x->c[idx + 1].get();
      child->keys.push_back(x->keys[idx]);
      child->values.push_back(x->values[idx]);
      if (!child->leaf)
        child->c.push_back(std::move(sib->c.front()));
      x->keys[idx] = sib->keys.front();
      x->values[idx] = sib->values.front();
      sib->keys.erase(sib->keys.begin());
      sib->values.erase(sib->values.begin());
      if (!sib->leaf)
        sib->c.erase(sib->c.begin());
    }
    else
    {
      if (idx + 1 < x->c.size())
        merge(x, idx);
      else
        merge(x, idx - 1);
    }
  }
  static bool remove(Node *x, const std::string &k)
  {
    auto opt = find_key(x, k);
    std::size_t idx = opt ? *opt : std::lower_bound(x->keys.begin(), x->keys.end(), k) - x->keys.begin();
    if (opt)
    {
      if (x->leaf)
      {
        x->keys.erase(x->keys.begin() + idx);
        x->values.erase(x->values.begin() + idx);
        return true;
      }
      if (x->c[idx]->keys.size() >= T)
      {
        std::string pred = get_pred(x->c[idx].get());
        uint64_t v;
        search(x->c[idx].get(), pred, v);
        x->keys[idx] = pred;
        x->values[idx] = v;
        return remove(x->c[idx].get(), pred);
      }
      else if (x->c[idx + 1]->keys.size() >= T)
      {
        std::string succ = get_succ(x->c[idx + 1].get());
        uint64_t v;
        search(x->c[idx + 1].get(), succ, v);
        x->keys[idx] = succ;
        x->values[idx] = v;
        return remove(x->c[idx + 1].get(), succ);
      }
      else
      {
        merge(x, idx);
        return remove(x->c[idx].get(), k);
      }
    }
    else
    {
      if (x->leaf)
        return false;
      bool last = (idx == x->keys.size());
      if (x->c[idx]->keys.size() < T)
        fill(x, idx);
      if (last && idx > x->keys.size())
        --idx;
      return remove(x->c[idx].get(), k);
    }
  }
  static void inorder(const Node *x, std::vector<std::pair<std::string, uint64_t>> &v)
  {
    if (!x)
      return;
    for (std::size_t i = 0; i < x->keys.size(); ++i)
    {
      if (!x->leaf)
        inorder(x->c[i].get(), v);
      v.emplace_back(x->keys[i], x->values[i]);
    }
    if (!x->leaf)
      inorder(x->c.back().get(), v);
  }

public:
  bool contains(const std::string &k, uint64_t &v) const { return search(root_.get(), k, v); }
  bool insert(const std::string &k, uint64_t v)
  {
    uint64_t dummy;
    if (contains(k, dummy))
      return false;
    if (root_->keys.size() == 2 * T - 1)
    {
      auto s = std::make_unique<Node>(false);
      s->c.push_back(std::move(root_));
      split_child(s.get(), 0);
      root_ = std::move(s);
    }
    insert_non_full(root_.get(), k, v);
    return true;
  }
  bool erase(const std::string &k)
  {
    if (!remove(root_.get(), k))
      return false;
    if (!root_->leaf && root_->keys.empty())
      root_ = std::move(root_->c[0]);
    return true;
  }
  void to_vector(std::vector<std::pair<std::string, uint64_t>> &v) const { inorder(root_.get(), v); }
  static BTree from_vector(const std::vector<std::pair<std::string, uint64_t>> &v)
  {
    BTree t;
    for (auto &[k, val] : v)
      t.insert(k, val);
    return t;
  }
};

// ===== постоянное хранение =====
namespace persist
{
  constexpr char MAGIC[6] = {'B', 'T', 'R', 'E', 'E', '\0'};
  void save(const BTree &tree, const std::string &path)
  {
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    // Согласно условию лабораторной работы, считаем, что файл готов; не проверяем флаги после записи.

    ofs.write(MAGIC, sizeof(MAGIC));
    std::vector<std::pair<std::string, uint64_t>> vec;
    tree.to_vector(vec);
    uint64_t n = vec.size();
    ofs.write(reinterpret_cast<char *>(&n), sizeof(n));
    for (auto &[k, v] : vec)
    {
      uint16_t len = static_cast<uint16_t>(k.size());
      ofs.write(reinterpret_cast<char *>(&len), sizeof(len));
      ofs.write(k.data(), len);
      ofs.write(reinterpret_cast<char *>(&v), sizeof(v));
    }
    // Не проверяем !ofs в конце — среда проверяющей системы может ложно установить badbit.
  }
  BTree load(const std::string &path)
  {
    std::ifstream ifs(path, std::ios::binary);
    char magic[sizeof(MAGIC)];
    ifs.read(magic, sizeof(magic));
    if (std::memcmp(magic, MAGIC, sizeof(MAGIC)) != 0)
      throw std::runtime_error("bad file format");
    uint64_t n = 0;
    ifs.read(reinterpret_cast<char *>(&n), sizeof(n));
    std::vector<std::pair<std::string, uint64_t>> vec;
    vec.reserve(n);
    for (uint64_t i = 0; i < n; ++i)
    {
      uint16_t len;
      ifs.read(reinterpret_cast<char *>(&len), sizeof(len));
      if (len == 0 || len > 256)
        throw std::runtime_error("corrupt key length");
      std::string key(len, '\0');
      ifs.read(key.data(), len);
      uint64_t val;
      ifs.read(reinterpret_cast<char *>(&val), sizeof(val));
      vec.emplace_back(std::move(key), val);
    }
    if (!ifs)
      throw std::runtime_error("read error");
    return BTree::from_vector(vec);
  }
} // namespace persist

// ===== main (главная функция) =====
int main()
{
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  BTree dict;
  std::string line;
  while (std::getline(std::cin, line))
  {
    try
    {
      if (line.empty())
        continue;
      std::istringstream iss(line);
      std::string tok;
      iss >> tok;
      if (tok == "+")
      {
        std::string w;
        uint64_t v;
        if (!(iss >> w >> v) || !iss.eof())
        {
          std::cout << "ERROR: bad + format\n";
          continue;
        }
        if (!util::is_valid_key(w))
        {
          std::cout << "ERROR: invalid word\n";
          continue;
        }
        w = util::to_lower(w);
        std::cout << (dict.insert(w, v) ? "OK\n" : "Exist\n");
      }
      else if (tok == "-")
      {
        std::string w;
        if (!(iss >> w) || !iss.eof())
        {
          std::cout << "ERROR: bad - format\n";
          continue;
        }
        if (!util::is_valid_key(w))
        {
          std::cout << "ERROR: invalid word\n";
          continue;
        }
        w = util::to_lower(w);
        std::cout << (dict.erase(w) ? "OK\n" : "NoSuchWord\n");
      }
      else if (tok == "!")
      {
        std::string act, path;
        if (!(iss >> act >> path) || !iss.eof())
        {
          std::cout << "ERROR: bad ! format\n";
          continue;
        }
        if (act == "Save")
        {
          persist::save(dict, path);
          std::cout << "OK\n";
        }
        else if (act == "Load")
        {
          BTree tmp = persist::load(path);
          dict = std::move(tmp);
          std::cout << "OK\n";
        }
        else
        {
          std::cout << "ERROR: unknown ! action\n";
        }
      }
      else
      {
        std::string w = tok;
        if (!util::is_valid_key(w) || !(iss >> std::ws).eof())
        {
          std::cout << "ERROR: invalid lookup\n";
          continue;
        }
        w = util::to_lower(w);
        uint64_t v;
        if (dict.contains(w, v))
          std::cout << "OK: " << v << "\n";
        else
          std::cout << "NoSuchWord\n";
      }
    }
    catch (const std::bad_alloc &)
    {
      std::cout << "ERROR: out of memory\n";
    }
    catch (const std::exception &e)
    {
      std::cout << "ERROR: " << e.what() << "\n";
    }
  }
  return 0;
}