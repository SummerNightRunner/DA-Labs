#include <bits/stdc++.h>
using namespace std;

namespace szip
{
  static constexpr uint8_t kVersion = 1;
  static constexpr uint8_t kFlagOrderAriThenLz = 1 << 0;
  static constexpr uint8_t kFlagHasName = 1 << 1;
  static constexpr uint8_t kFlagHasCrc = 1 << 2;
  static constexpr size_t kSymbolCount = 257;
  static constexpr uint32_t kMaxFreqTotal = 1u << 24;

  struct Header
  {
    uint8_t version = kVersion;
    uint8_t flags = 0;
    uint8_t level = 6;
    uint64_t original_size = 0;
    uint32_t crc32 = 0;
    string filename;
    array<uint32_t, kSymbolCount> counts{};
  };

  static void write_u8(ostream &out, uint8_t v)
  {
    out.put(static_cast<char>(v));
  }

  static void write_u16(ostream &out, uint16_t v)
  {
    out.put(static_cast<char>(v & 0xFF));
    out.put(static_cast<char>((v >> 8) & 0xFF));
  }

  static void write_u32(ostream &out, uint32_t v)
  {
    for (int i = 0; i < 4; ++i)
      out.put(static_cast<char>((v >> (8 * i)) & 0xFF));
  }

  static void write_u64(ostream &out, uint64_t v)
  {
    for (int i = 0; i < 8; ++i)
      out.put(static_cast<char>((v >> (8 * i)) & 0xFF));
  }

  static bool read_u8(istream &in, uint8_t &v)
  {
    int c = in.get();
    if (c == EOF)
      return false;
    v = static_cast<uint8_t>(c);
    return true;
  }

  static bool read_u16(istream &in, uint16_t &v)
  {
    uint8_t b0, b1;
    if (!read_u8(in, b0) || !read_u8(in, b1))
      return false;
    v = static_cast<uint16_t>(b0 | (b1 << 8));
    return true;
  }

  static bool read_u32(istream &in, uint32_t &v)
  {
    uint8_t b[4];
    for (int i = 0; i < 4; ++i)
    {
      if (!read_u8(in, b[i]))
        return false;
    }
    v = static_cast<uint32_t>(b[0] | (b[1] << 8) | (b[2] << 16) | (b[3] << 24));
    return true;
  }

  static bool read_u64(istream &in, uint64_t &v)
  {
    uint8_t b[8];
    for (int i = 0; i < 8; ++i)
    {
      if (!read_u8(in, b[i]))
        return false;
    }
    v = 0;
    for (int i = 0; i < 8; ++i)
      v |= static_cast<uint64_t>(b[i]) << (8 * i);
    return true;
  }

  static bool write_header(ostream &out, const Header &h)
  {
    out.write("SZIP", 4);
    write_u8(out, h.version);
    write_u8(out, h.flags);
    write_u8(out, h.level);
    write_u8(out, 0);
    write_u64(out, h.original_size);
    if (h.flags & kFlagHasCrc)
      write_u32(out, h.crc32);
    if (h.flags & kFlagHasName)
    {
      if (h.filename.size() > 0xFFFF)
        return false;
      write_u16(out, static_cast<uint16_t>(h.filename.size()));
      out.write(h.filename.data(), static_cast<streamsize>(h.filename.size()));
    }
    for (uint32_t c : h.counts)
      write_u32(out, c);
    return static_cast<bool>(out);
  }

  static bool read_header(istream &in, Header &h)
  {
    char magic[4];
    if (!in.read(magic, 4))
      return false;
    if (memcmp(magic, "SZIP", 4) != 0)
      return false;
    if (!read_u8(in, h.version))
      return false;
    if (h.version != kVersion)
      return false;
    if (!read_u8(in, h.flags))
      return false;
    if (!read_u8(in, h.level))
      return false;
    uint8_t reserved = 0;
    if (!read_u8(in, reserved))
      return false;
    if (!read_u64(in, h.original_size))
      return false;
    if (h.flags & kFlagHasCrc)
    {
      if (!read_u32(in, h.crc32))
        return false;
    }
    if (h.flags & kFlagHasName)
    {
      uint16_t name_len = 0;
      if (!read_u16(in, name_len))
        return false;
      h.filename.resize(name_len);
      if (!in.read(&h.filename[0], name_len))
        return false;
    }
    for (size_t i = 0; i < kSymbolCount; ++i)
    {
      uint32_t c = 0;
      if (!read_u32(in, c))
        return false;
      h.counts[i] = c;
    }
    return true;
  }

  struct Crc32
  {
    uint32_t table[256]{};
    Crc32()
    {
      for (uint32_t i = 0; i < 256; ++i)
      {
        uint32_t c = i;
        for (int j = 0; j < 8; ++j)
          c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        table[i] = c;
      }
    }
    uint32_t compute(const vector<uint8_t> &data) const
    {
      uint32_t c = 0xFFFFFFFFu;
      for (uint8_t b : data)
        c = table[(c ^ b) & 0xFFu] ^ (c >> 8);
      return c ^ 0xFFFFFFFFu;
    }
  };

  struct BitWriter
  {
    vector<uint8_t> data;
    uint8_t cur = 0;
    int bits = 0;
    void write_bit(int bit)
    {
      cur = static_cast<uint8_t>((cur << 1) | (bit & 1));
      ++bits;
      if (bits == 8)
      {
        data.push_back(cur);
        cur = 0;
        bits = 0;
      }
    }
    void flush()
    {
      if (bits > 0)
      {
        cur <<= (8 - bits);
        data.push_back(cur);
        cur = 0;
        bits = 0;
      }
    }
  };

  struct BitReader
  {
    const vector<uint8_t> &data;
    size_t idx = 0;
    int bits_left = 0;
    uint8_t cur = 0;
    explicit BitReader(const vector<uint8_t> &src) : data(src) {}
    int read_bit()
    {
      if (bits_left == 0)
      {
        if (idx >= data.size())
          return 0;
        cur = data[idx++];
        bits_left = 8;
      }
      int bit = (cur & 0x80) ? 1 : 0;
      cur <<= 1;
      --bits_left;
      return bit;
    }
  };

  struct FrequencyTable
  {
    array<uint32_t, kSymbolCount> counts{};
    array<uint32_t, kSymbolCount + 1> cumulative{};
    uint32_t total = 0;
    void build_cumulative()
    {
      cumulative[0] = 0;
      for (size_t i = 0; i < kSymbolCount; ++i)
        cumulative[i + 1] = cumulative[i] + counts[i];
      total = cumulative[kSymbolCount];
    }
  };

  static FrequencyTable build_counts(const vector<uint8_t> &data)
  {
    FrequencyTable ft;
    for (size_t i = 0; i < kSymbolCount; ++i)
      ft.counts[i] = 0;
    for (uint8_t b : data)
      ft.counts[b]++;
    ft.counts[256] = 1;
    uint64_t sum = 0;
    for (uint32_t c : ft.counts)
      sum += c;
    if (sum > kMaxFreqTotal)
    {
      for (size_t i = 0; i < kSymbolCount; ++i)
      {
        uint32_t scaled = static_cast<uint32_t>(
            max<uint64_t>(1, (static_cast<uint64_t>(ft.counts[i]) * kMaxFreqTotal) / sum));
        ft.counts[i] = scaled;
      }
    }
    ft.build_cumulative();
    return ft;
  }

  struct ArithmeticEncoder
  {
    static constexpr uint32_t kTop = 0xFFFFFFFFu;
    static constexpr uint32_t kHalf = 0x80000000u;
    static constexpr uint32_t kQuarter = 0x40000000u;
    static constexpr uint32_t kThreeQuarter = 0xC0000000u;

    uint32_t low = 0;
    uint32_t high = kTop;
    uint32_t pending = 0;
    const FrequencyTable &freq;
    BitWriter &out;

    ArithmeticEncoder(const FrequencyTable &f, BitWriter &bw) : freq(f), out(bw) {}

    void output_bit(int bit)
    {
      out.write_bit(bit);
      while (pending > 0)
      {
        out.write_bit(bit ^ 1);
        --pending;
      }
    }

    void encode_symbol(uint16_t sym)
    {
      uint64_t range = static_cast<uint64_t>(high) - low + 1;
      uint32_t c_low = freq.cumulative[sym];
      uint32_t c_high = freq.cumulative[sym + 1];
      high = low + static_cast<uint32_t>((range * c_high) / freq.total - 1);
      low = low + static_cast<uint32_t>((range * c_low) / freq.total);

      while (true)
      {
        if (high < kHalf)
        {
          output_bit(0);
        }
        else if (low >= kHalf)
        {
          output_bit(1);
          low -= kHalf;
          high -= kHalf;
        }
        else if (low >= kQuarter && high < kThreeQuarter)
        {
          ++pending;
          low -= kQuarter;
          high -= kQuarter;
        }
        else
        {
          break;
        }
        low <<= 1;
        high = (high << 1) | 1;
      }
    }

    void finish()
    {
      ++pending;
      if (low < kQuarter)
        output_bit(0);
      else
        output_bit(1);
      out.flush();
    }
  };

  struct ArithmeticDecoder
  {
    static constexpr uint32_t kTop = 0xFFFFFFFFu;
    static constexpr uint32_t kHalf = 0x80000000u;
    static constexpr uint32_t kQuarter = 0x40000000u;
    static constexpr uint32_t kThreeQuarter = 0xC0000000u;

    uint32_t low = 0;
    uint32_t high = kTop;
    uint32_t code = 0;
    const FrequencyTable &freq;
    BitReader &in;

    ArithmeticDecoder(const FrequencyTable &f, BitReader &br) : freq(f), in(br)
    {
      for (int i = 0; i < 32; ++i)
        code = (code << 1) | in.read_bit();
    }

    uint16_t decode_symbol()
    {
      uint64_t range = static_cast<uint64_t>(high) - low + 1;
      uint64_t scaled = ((static_cast<uint64_t>(code) - low + 1) * freq.total - 1) / range;
      uint16_t sym = 0;
      while (freq.cumulative[sym + 1] <= scaled)
        ++sym;

      uint32_t c_low = freq.cumulative[sym];
      uint32_t c_high = freq.cumulative[sym + 1];
      high = low + static_cast<uint32_t>((range * c_high) / freq.total - 1);
      low = low + static_cast<uint32_t>((range * c_low) / freq.total);

      while (true)
      {
        if (high < kHalf)
        {
        }
        else if (low >= kHalf)
        {
          low -= kHalf;
          high -= kHalf;
          code -= kHalf;
        }
        else if (low >= kQuarter && high < kThreeQuarter)
        {
          low -= kQuarter;
          high -= kQuarter;
          code -= kQuarter;
        }
        else
        {
          break;
        }
        low <<= 1;
        high = (high << 1) | 1;
        code = (code << 1) | in.read_bit();
      }
      return sym;
    }
  };

  static vector<uint8_t> arithmetic_encode(const vector<uint8_t> &data, const FrequencyTable &ft)
  {
    BitWriter bw;
    ArithmeticEncoder enc(ft, bw);
    for (uint8_t b : data)
      enc.encode_symbol(b);
    enc.encode_symbol(256);
    enc.finish();
    return bw.data;
  }

  static vector<uint8_t> arithmetic_decode(const vector<uint8_t> &data, const FrequencyTable &ft)
  {
    BitReader br(data);
    ArithmeticDecoder dec(ft, br);
    vector<uint8_t> out;
    while (true)
    {
      uint16_t sym = dec.decode_symbol();
      if (sym == 256)
        break;
      out.push_back(static_cast<uint8_t>(sym));
    }
    return out;
  }

  static void encode_varint(uint64_t v, vector<uint8_t> &out)
  {
    while (v >= 0x80)
    {
      out.push_back(static_cast<uint8_t>(v | 0x80));
      v >>= 7;
    }
    out.push_back(static_cast<uint8_t>(v));
  }

  static bool decode_varint(const vector<uint8_t> &in, size_t &idx, uint64_t &v)
  {
    v = 0;
    int shift = 0;
    while (idx < in.size())
    {
      uint8_t b = in[idx++];
      v |= static_cast<uint64_t>(b & 0x7F) << shift;
      if ((b & 0x80) == 0)
        return true;
      shift += 7;
      if (shift > 56)
        return false;
    }
    return false;
  }

  struct SuffixArray
  {
    vector<int> sa, rank, lcp, lg;
    vector<vector<int>> minTable;

    explicit SuffixArray(const vector<uint8_t> &s)
    {
      build_sa(s);
      build_lcp(s);
      build_sparse();
    }

    void build_sa(const vector<uint8_t> &s)
    {
      int n = static_cast<int>(s.size());
      sa.resize(n);
      rank.resize(n);
      vector<int> tmp(n);
      for (int i = 0; i < n; ++i)
      {
        sa[i] = i;
        rank[i] = static_cast<int>(s[i]);
      }
      for (int k = 1;; k <<= 1)
      {
        auto cmp = [&](int a, int b)
        {
          if (rank[a] != rank[b])
            return rank[a] < rank[b];
          int ra = a + k < n ? rank[a + k] : -1;
          int rb = b + k < n ? rank[b + k] : -1;
          return ra < rb;
        };
        sort(sa.begin(), sa.end(), cmp);
        tmp[sa[0]] = 0;
        for (int i = 1; i < n; ++i)
          tmp[sa[i]] = tmp[sa[i - 1]] + (cmp(sa[i - 1], sa[i]) ? 1 : 0);
        for (int i = 0; i < n; ++i)
          rank[i] = tmp[i];
        if (rank[sa.back()] == n - 1)
          break;
      }
    }

    void build_lcp(const vector<uint8_t> &s)
    {
      int n = static_cast<int>(s.size());
      lcp.assign(n, 0);
      int k = 0;
      for (int i = 0; i < n; ++i)
      {
        int r = rank[i];
        if (r == 0)
        {
          k = 0;
          continue;
        }
        int j = sa[r - 1];
        while (i + k < n && j + k < n && s[i + k] == s[j + k])
          ++k;
        lcp[r] = k;
        if (k)
          --k;
      }
    }

    void build_sparse()
    {
      int n = static_cast<int>(lcp.size());
      lg.resize(n + 1);
      for (int i = 2; i <= n; ++i)
        lg[i] = lg[i / 2] + 1;
      int K = lg[n] + 1;
      minTable.assign(K, vector<int>());
      minTable[0] = lcp;
      for (int k = 1; (1 << k) <= n; ++k)
      {
        minTable[k].resize(n);
        for (int i = 0; i + (1 << k) <= n; ++i)
          minTable[k][i] = min(minTable[k - 1][i], minTable[k - 1][i + (1 << (k - 1))]);
      }
    }

    int rmq(int l, int r) const
    {
      if (l > r)
        return INT_MAX;
      int k = lg[r - l + 1];
      return min(minTable[k][l], minTable[k][r - (1 << k) + 1]);
    }

    pair<int, int> interval_with_len(int r, int len) const
    {
      int n = static_cast<int>(sa.size());
      int L = r, R = r;
      if (len == 0)
        return {L, R};
      int lo = 0, hi = r;
      while (lo < hi)
      {
        int mid = (lo + hi) / 2;
        if (rmq(mid + 1, r) >= len)
          hi = mid;
        else
          lo = mid + 1;
      }
      L = lo;
      lo = r;
      hi = n - 1;
      while (lo < hi)
      {
        int mid = (lo + hi + 1) / 2;
        if (rmq(r + 1, mid) >= len)
          lo = mid;
        else
          hi = mid - 1;
      }
      R = lo;
      return {L, R};
    }
  };

  struct SegmentTreeMax
  {
    int n = 0;
    vector<int> tree;
    explicit SegmentTreeMax(const vector<int> &arr)
    {
      n = static_cast<int>(arr.size());
      tree.assign(4 * max(1, n), -1);
      if (n > 0)
        build(1, 0, n - 1, arr);
    }
    void build(int v, int l, int r, const vector<int> &arr)
    {
      if (l == r)
      {
        tree[v] = arr[l];
        return;
      }
      int m = (l + r) / 2;
      build(v * 2, l, m, arr);
      build(v * 2 + 1, m + 1, r, arr);
      tree[v] = max(tree[v * 2], tree[v * 2 + 1]);
    }
    int query_max_less(int v, int l, int r, int ql, int qr, int limit) const
    {
      if (r < ql || l > qr)
        return -1;
      if (tree[v] < limit && l >= ql && r <= qr)
        return tree[v];
      if (l == r)
        return (tree[v] < limit ? tree[v] : -1);
      int m = (l + r) / 2;
      int left = query_max_less(v * 2, l, m, ql, qr, limit);
      int right = query_max_less(v * 2 + 1, m + 1, r, ql, qr, limit);
      return max(left, right);
    }
    int query_max_less(int l, int r, int limit) const
    {
      if (n == 0 || l > r)
        return -1;
      return query_max_less(1, 0, n - 1, l, r, limit);
    }
  };

  static vector<uint8_t> lz77_encode(const vector<uint8_t> &data, int level)
  {
    vector<uint8_t> out;
    int n = static_cast<int>(data.size());
    if (n == 0)
      return out;

    int window = 1 << (10 + max(1, min(9, level)));
    SuffixArray sa(data);
    SegmentTreeMax seg(sa.sa);
    const vector<int> &rank = sa.rank;

    int i = 0;
    while (i < n)
    {
      int r = rank[i];
      int low = 0, high = n - i;
      while (low < high)
      {
        int mid = (low + high + 1) / 2;
        auto range = sa.interval_with_len(r, mid);
        int pos = seg.query_max_less(range.first, range.second, i);
        if (pos != -1 && pos >= i - window)
          low = mid;
        else
          high = mid - 1;
      }
      int best_len = low;
      if (best_len == 0)
      {
        out.push_back(0x00);
        out.push_back(data[i]);
        ++i;
        continue;
      }
      auto range = sa.interval_with_len(r, best_len);
      int best_pos = seg.query_max_less(range.first, range.second, i);
      int offset = i - best_pos;
      if (i + best_len < n)
      {
        out.push_back(0x01);
        encode_varint(static_cast<uint64_t>(offset), out);
        encode_varint(static_cast<uint64_t>(best_len), out);
        out.push_back(data[i + best_len]);
        i += best_len + 1;
      }
      else
      {
        out.push_back(0x02);
        encode_varint(static_cast<uint64_t>(offset), out);
        encode_varint(static_cast<uint64_t>(best_len), out);
        i += best_len;
      }
    }
    return out;
  }

  static bool lz77_decode(const vector<uint8_t> &data, vector<uint8_t> &out)
  {
    size_t idx = 0;
    while (idx < data.size())
    {
      uint8_t tag = data[idx++];
      if (tag == 0x00)
      {
        if (idx >= data.size())
          return false;
        out.push_back(data[idx++]);
        continue;
      }
      if (tag != 0x01 && tag != 0x02)
        return false;
      uint64_t offset = 0, length = 0;
      if (!decode_varint(data, idx, offset))
        return false;
      if (!decode_varint(data, idx, length))
        return false;
      if (offset == 0 || offset > out.size())
        return false;
      size_t start = out.size() - static_cast<size_t>(offset);
      for (size_t k = 0; k < length; ++k)
        out.push_back(out[start + k]);
      if (tag == 0x01)
      {
        if (idx >= data.size())
          return false;
        out.push_back(data[idx++]);
      }
    }
    return true;
  }

  static vector<uint8_t> read_all(istream &in)
  {
    vector<uint8_t> data;
    char buf[4096];
    while (in)
    {
      in.read(buf, sizeof(buf));
      streamsize got = in.gcount();
      if (got <= 0)
        break;
      data.insert(data.end(), buf, buf + got);
    }
    return data;
  }

  static bool write_all(ostream &out, const vector<uint8_t> &data)
  {
    if (!data.empty())
      out.write(reinterpret_cast<const char *>(data.data()), static_cast<streamsize>(data.size()));
    return static_cast<bool>(out);
  }

  struct Options
  {
    bool decompress = false;
    bool to_stdout = false;
    bool keep = false;
    bool list = false;
    bool recursive = false;
    bool test = false;
    bool order_ari_then_lz = false;
    int level = 6;
  };

  static string base_name(const string &path)
  {
    return filesystem::path(path).filename().string();
  }

  static string out_name_compress(const string &path)
  {
    return path + ".szip";
  }

  static string out_name_decompress(const string &path)
  {
    if (path.size() >= 5 && path.substr(path.size() - 5) == ".szip")
      return path.substr(0, path.size() - 5);
    return path + ".out";
  }

  static bool compress_stream(istream &in, ostream &out, const Options &opt, const string &name_hint)
  {
    vector<uint8_t> input = read_all(in);
    Header h;
    h.level = static_cast<uint8_t>(opt.level);
    h.flags = 0;
    if (opt.order_ari_then_lz)
      h.flags |= kFlagOrderAriThenLz;
    h.original_size = input.size();
    if (!name_hint.empty())
    {
      h.flags |= kFlagHasName;
      h.filename = name_hint;
    }
    Crc32 crc;
    h.flags |= kFlagHasCrc;
    h.crc32 = crc.compute(input);

    vector<uint8_t> payload;
    if (opt.order_ari_then_lz)
    {
      FrequencyTable ft = build_counts(input);
      h.counts = ft.counts;
      vector<uint8_t> ar = arithmetic_encode(input, ft);
      payload = lz77_encode(ar, opt.level);
    }
    else
    {
      vector<uint8_t> lz = lz77_encode(input, opt.level);
      FrequencyTable ft = build_counts(lz);
      h.counts = ft.counts;
      payload = arithmetic_encode(lz, ft);
    }

    if (!write_header(out, h))
      return false;
    return write_all(out, payload);
  }

  static bool decompress_stream(istream &in, ostream &out, bool write_output, bool verify_crc)
  {
    Header h;
    if (!read_header(in, h))
      return false;
    vector<uint8_t> payload = read_all(in);

    FrequencyTable ft;
    ft.counts = h.counts;
    ft.build_cumulative();

    vector<uint8_t> output;
    if (h.flags & kFlagOrderAriThenLz)
    {
      vector<uint8_t> lz;
      if (!lz77_decode(payload, lz))
        return false;
      output = arithmetic_decode(lz, ft);
    }
    else
    {
      vector<uint8_t> lz = arithmetic_decode(payload, ft);
      if (!lz77_decode(lz, output))
        return false;
    }

    if (output.size() != h.original_size)
      return false;
    if (verify_crc && (h.flags & kFlagHasCrc))
    {
      Crc32 crc;
      if (crc.compute(output) != h.crc32)
        return false;
    }
    if (write_output)
      return write_all(out, output);
    return true;
  }

  static void print_list_line(const string &path, const Header &h, uintmax_t csize)
  {
    double ratio = h.original_size == 0 ? 0.0 : (100.0 * static_cast<double>(csize) / h.original_size);
    cout << setw(12) << csize << " " << setw(12) << h.original_size << " ";
    cout << fixed << setprecision(1) << ratio << "% ";
    cout << (h.flags & kFlagOrderAriThenLz ? "ARI->LZ" : "LZ->ARI") << " ";
    cout << "L" << static_cast<int>(h.level) << " ";
    cout << (h.flags & kFlagHasName ? h.filename : base_name(path)) << "\n";
  }

  static int process_file(const string &path, const Options &opt)
  {
    if (opt.list)
    {
      ifstream in(path, ios::binary);
      if (!in)
        return 1;
      Header h;
      if (!read_header(in, h))
        return 1;
      uintmax_t csize = 0;
      error_code ec;
      csize = filesystem::file_size(path, ec);
      if (ec)
        csize = 0;
      print_list_line(path, h, csize);
      return 0;
    }

    if (opt.decompress || opt.test)
    {
      ifstream in(path, ios::binary);
      if (!in)
        return 1;
      if (opt.to_stdout)
      {
        return decompress_stream(in, cout, !opt.test, true) ? 0 : 1;
      }
      string out_path = out_name_decompress(path);
      if (opt.test)
      {
        return decompress_stream(in, cout, false, true) ? 0 : 1;
      }
      ofstream out(out_path, ios::binary);
      if (!out)
        return 1;
      if (!decompress_stream(in, out, true, true))
        return 1;
      if (!opt.keep)
        filesystem::remove(path);
      return 0;
    }

    ifstream in(path, ios::binary);
    if (!in)
      return 1;
    if (opt.to_stdout)
    {
      return compress_stream(in, cout, opt, base_name(path)) ? 0 : 1;
    }
    string out_path = out_name_compress(path);
    ofstream out(out_path, ios::binary);
    if (!out)
      return 1;
    if (!compress_stream(in, out, opt, base_name(path)))
      return 1;
    if (!opt.keep)
      filesystem::remove(path);
    return 0;
  }

  static void usage()
  {
    cout << "SwagaZIP [-c] [-d] [-k] [-l] [-r] [-t] [-1..-9] [--order=lz77-ari|ari-lz77] [files|-]\n";
  }

} // namespace szip

int main(int argc, char **argv)
{
  using namespace szip;
  ios::sync_with_stdio(false);
  cin.tie(nullptr);

  Options opt;
  vector<string> inputs;
  for (int i = 1; i < argc; ++i)
  {
    string arg = argv[i];
    if (arg == "-d")
      opt.decompress = true;
    else if (arg == "-c")
      opt.to_stdout = true;
    else if (arg == "-k")
      opt.keep = true;
    else if (arg == "-l")
      opt.list = true;
    else if (arg == "-r")
      opt.recursive = true;
    else if (arg == "-t")
      opt.test = true;
    else if (arg.size() == 2 && arg[0] == '-' && arg[1] >= '1' && arg[1] <= '9')
      opt.level = arg[1] - '0';
    else if (arg.rfind("--order=", 0) == 0)
    {
      string val = arg.substr(8);
      if (val == "ari-lz77")
        opt.order_ari_then_lz = true;
      else if (val == "lz77-ari")
        opt.order_ari_then_lz = false;
      else
      {
        usage();
        return 1;
      }
    }
    else if (arg == "-h" || arg == "--help")
    {
      usage();
      return 0;
    }
    else
    {
      inputs.push_back(arg);
    }
  }

  if (opt.list)
  {
    cout << "   compressed    original  ratio  order level name\n";
  }

  if (inputs.empty())
  {
    if (opt.list)
    {
      usage();
      return 1;
    }
    if (opt.decompress || opt.test)
    {
      return decompress_stream(cin, cout, !opt.test, true) ? 0 : 1;
    }
    return compress_stream(cin, cout, opt, "") ? 0 : 1;
  }

  int status = 0;
  for (const string &path : inputs)
  {
    if (path == "-")
    {
      if (opt.list)
      {
        status = 1;
        continue;
      }
      if (opt.decompress || opt.test)
      {
        if (!decompress_stream(cin, cout, !opt.test, true))
          status = 1;
      }
      else
      {
        if (!compress_stream(cin, cout, opt, ""))
          status = 1;
      }
      continue;
    }

    error_code ec;
    filesystem::file_status st = filesystem::status(path, ec);
    if (ec)
    {
      status = 1;
      continue;
    }
    if (filesystem::is_directory(st))
    {
      if (!opt.recursive)
      {
        status = 1;
        continue;
      }
      for (auto &entry : filesystem::recursive_directory_iterator(path))
      {
        if (!entry.is_regular_file())
          continue;
        if (process_file(entry.path().string(), opt) != 0)
          status = 1;
      }
    }
    else
    {
      if (process_file(path, opt) != 0)
        status = 1;
    }
  }

  return status;
}
