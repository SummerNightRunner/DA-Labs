#include <bits/stdc++.h>
using namespace std;

struct SuffixArray
{
  vector<int> sa, rank, lcp, lg, minTable[18];

  explicit SuffixArray(const string &s)
  {
    build_sa(s);
    build_lcp(s);
    build_sparse();
  }

  void build_sa(const string &s)
  {
    int n = static_cast<int>(s.size());
    sa.resize(n);
    rank.resize(n);
    vector<int> tmp(n);
    for (int i = 0; i < n; ++i)
    {
      sa[i] = i;
      rank[i] = s[i];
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

  void build_lcp(const string &s)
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
    for (int k = 0; k < 18; ++k)
      minTable[k].clear();
    minTable[0] = lcp;
    for (int k = 1; (1 << k) <= n; ++k)
    {
      minTable[k].resize(n);
      for (int i = 0; i + (1 << k) <= n; ++i)
      {
        minTable[k][i] = min(minTable[k - 1][i], minTable[k - 1][i + (1 << (k - 1))]);
      }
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
  int n;
  vector<int> tree;
  explicit SegmentTreeMax(const vector<int> &arr)
  {
    n = static_cast<int>(arr.size());
    tree.assign(4 * n, -1);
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
    return query_max_less(1, 0, n - 1, l, r, limit);
  }
};

int main()
{
  ios::sync_with_stdio(false);
  cin.tie(nullptr);

  string command;
  if (!(cin >> command))
    return 0;
  if (command == "compress")
  {
    string text;
    if (!(cin >> text))
      text.clear();
    int n = static_cast<int>(text.size());
    if (n == 0)
      return 0;

    SuffixArray sa(text);
    SegmentTreeMax seg(sa.sa);
    vector<int> rank = sa.rank;

    int i = 0;
    while (i < n)
    {
      int r = rank[i];
      int low = 0, high = n - i;
      while (low < high)
      {
        int mid = (low + high + 1) / 2;
        auto [L, R] = sa.interval_with_len(r, mid);
        int pos = seg.query_max_less(L, R, i);
        if (pos != -1)
          low = mid;
        else
          high = mid - 1;
      }
      int best_len = low;
      if (best_len == 0)
      {
        cout << 0 << ' ' << 0 << ' ' << text[i] << '\n';
        ++i;
        continue;
      }
      auto [L, R] = sa.interval_with_len(r, best_len);
      int best_pos = seg.query_max_less(L, R, i);
      int offset = i - best_pos;
      if (i + best_len < n)
      {
        char next_char = text[i + best_len];
        cout << offset << ' ' << best_len << ' ' << next_char << '\n';
        i += best_len + 1;
      }
      else
      {
        cout << offset << ' ' << best_len << '\n';
        i += best_len;
      }
    }
  }
  else if (command == "decompress")
  {
    string line;
    getline(cin, line);
    string result;
    while (getline(cin, line))
    {
      if (line.empty())
        continue;
      stringstream ss(line);
      int offset, len;
      if (!(ss >> offset >> len))
        continue;
      char ch;
      bool has_char = static_cast<bool>(ss >> ch);
      int start_pos = static_cast<int>(result.size()) - offset;
      for (int k = 0; k < len; ++k)
        result.push_back(result[start_pos + k]);
      if (has_char)
        result.push_back(ch);
    }
    cout << result;
  }
  return 0;
}