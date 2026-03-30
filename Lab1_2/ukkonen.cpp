#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
using namespace std;

struct Node
{
  vector<pair<unsigned char, int>> ch;
  int start, end, link;
  Node(int s = -1, int e = -1) : start(s), end(e), link(0) { ch.reserve(4); }
};

struct SuffixTree
{
  string T;
  vector<Node> st;
  int root, activeNode, activeEdge, activeLength, remaining, leafEnd, lastNewNode;

  SuffixTree(const string &text) { build(text); }

  inline int newNode(int start, int end)
  {
    st.emplace_back(start, end);
    return (int)st.size() - 1;
  }

  inline int edgeEnd(int v) const { return st[v].end == -1 ? leafEnd : st[v].end; }
  inline int edgeLength(int v) const { return v == root ? 0 : edgeEnd(v) - st[v].start + 1; }

  inline int getChild(int v, unsigned char c)
  {
    for (auto &p : st[v].ch)
      if (p.first == c)
        return p.second;
    return -1;
  }
  inline void setChild(int v, unsigned char c, int u)
  {
    for (auto &p : st[v].ch)
      if (p.first == c)
      {
        p.second = u;
        return;
      }
    st[v].ch.emplace_back(c, u);
  }

  inline bool walkDown(int v)
  {
    int len = edgeLength(v);
    if (activeLength >= len)
    {
      activeEdge += len;
      activeLength -= len;
      activeNode = v;
      return true;
    }
    return false;
  }

  void extend(int pos)
  {
    leafEnd = pos;
    remaining++;
    lastNewNode = -1;
    while (remaining > 0)
    {
      if (activeLength == 0)
        activeEdge = pos;
      unsigned char ae = (unsigned char)T[activeEdge];
      int nxt = getChild(activeNode, ae);

      if (nxt == -1)
      {
        int leaf = newNode(pos, -1);
        setChild(activeNode, ae, leaf);
        if (lastNewNode != -1)
        {
          st[lastNewNode].link = activeNode;
          lastNewNode = -1;
        }
      }
      else
      {
        if (walkDown(nxt))
          continue;
        unsigned char nextChar = (unsigned char)T[st[nxt].start + activeLength];
        if (nextChar == (unsigned char)T[pos])
        {
          if (lastNewNode != -1 && activeNode != root)
          {
            st[lastNewNode].link = activeNode;
            lastNewNode = -1;
          }
          activeLength++;
          break;
        }
        int splitEnd = st[nxt].start + activeLength - 1;
        int split = newNode(st[nxt].start, splitEnd);
        setChild(activeNode, ae, split);

        st[nxt].start += activeLength;
        setChild(split, (unsigned char)T[st[nxt].start], nxt);

        int leaf = newNode(pos, -1);
        setChild(split, (unsigned char)T[pos], leaf);

        if (lastNewNode != -1)
          st[lastNewNode].link = split;
        lastNewNode = split;
      }

      remaining--;
      if (activeNode == root && activeLength > 0)
      {
        activeLength--;
        activeEdge = pos - remaining + 1;
      }
      else if (activeNode != root)
      {
        activeNode = st[activeNode].link == 0 ? root : st[activeNode].link;
      }
    }
  }

  void build(const string &text)
  {
    T = text;
    root = newNode(-1, -1);
    st[root].link = 0;
    activeNode = root;
    activeEdge = -1;
    activeLength = 0;
    remaining = 0;
    leafEnd = -1;
    lastNewNode = -1;
    for (int i = 0; i < (int)T.size(); ++i)
      extend(i);
  }
};

static inline void trim_cr(string &s)
{
  if (!s.empty() && s.back() == '\r')
    s.pop_back();
}

pair<unsigned char, unsigned char> pickSeparators(const string &a, const string &b)
{
  vector<bool> used(256, false);
  for (unsigned char c : a)
    used[c] = true;
  for (unsigned char c : b)
    used[c] = true;
  int f = -1, s = -1;
  for (int x = 1; x < 256; ++x)
    if (!used[x])
    {
      if (f == -1)
        f = x;
      else
      {
        s = x;
        break;
      }
    }
  if (f == -1 || s == -1)
  {
    f = 1;
    s = 2;
  }
  return {(unsigned char)f, (unsigned char)s};
}

struct Frame
{
  int v, it, depth;
};

int main()
{
  ios::sync_with_stdio(false);
  cin.tie(nullptr);

  string s1, s2;
  if (!getline(cin, s1))
    return 0;
  trim_cr(s1);
  if (!getline(cin, s2))
    s2 = "";
  trim_cr(s2);
  if (s1.empty() || s2.empty())
  {
    cout << 0 << "\n";
    return 0;
  }

  auto [sep1, sep2] = pickSeparators(s1, s2);
  string T;
  T.reserve(s1.size() + s2.size() + 2);
  T = s1;
  T.push_back((char)sep1);
  T += s2;
  T.push_back((char)sep2);
  int pos_sep1 = (int)s1.size();
  int pos_sep2 = (int)s1.size() + 1 + (int)s2.size();

  SuffixTree st(T);

  int N = (int)st.st.size();
  vector<int> mask(N, 0), leaf1(N, -1), leaf2(N, -1);

  int best = 0;
  vector<Frame> stack;
  stack.reserve(N);
  stack.push_back({st.root, 0, 0});

  while (!stack.empty())
  {
    Frame &f = stack.back();
    if (f.it < (int)st.st[f.v].ch.size())
    {
      auto [c, u] = st.st[f.v].ch[f.it++];
      int len = st.edgeLength(u);
      stack.push_back({u, 0, f.depth + len});
    }
    else
    {
      if (st.st[f.v].ch.empty())
      {
        int leafEnd = st.edgeEnd(f.v);
        int suffixIndex = leafEnd - f.depth + 1;
        int m = 0;
        if (suffixIndex < pos_sep1)
        {
          m = 1;
          leaf1[f.v] = suffixIndex;
        }
        else if (suffixIndex > pos_sep1 && suffixIndex < pos_sep2)
        {
          m = 2;
          leaf2[f.v] = suffixIndex;
        }
        mask[f.v] = m;
      }
      else
      {
        int m = 0, s1pos = -1, s2pos = -1;
        for (auto &kv : st.st[f.v].ch)
        {
          int u = kv.second;
          m |= mask[u];
          if (s1pos == -1 && leaf1[u] != -1)
            s1pos = leaf1[u];
          if (s2pos == -1 && leaf2[u] != -1)
            s2pos = leaf2[u];
        }
        mask[f.v] = m;
        leaf1[f.v] = s1pos;
        leaf2[f.v] = s2pos;
      }
      if (mask[f.v] == 3 && f.depth > best)
        best = f.depth;
      stack.pop_back();
    }
  }

  if (best == 0)
  {
    cout << 0 << "\n";
    return 0;
  }

  vector<int> starts;
  starts.reserve(128);
  stack.clear();
  stack.push_back({st.root, 0, 0});
  while (!stack.empty())
  {
    Frame &f = stack.back();
    if (f.it == 0)
    {
      if (mask[f.v] == 3 && f.depth == best)
      {
        int s = leaf1[f.v] != -1 ? leaf1[f.v] : leaf2[f.v];
        if (s != -1)
          starts.push_back(s);
      }
    }
    if (f.it < (int)st.st[f.v].ch.size())
    {
      auto [c, u] = st.st[f.v].ch[f.it++];
      int len = st.edgeLength(u);
      stack.push_back({u, 0, f.depth + len});
    }
    else
    {
      stack.pop_back();
    }
  }

  struct Cmp
  {
    const string *T;
    int L;
    bool operator()(int a, int b) const
    {
      if (a == b)
        return false;
      for (int i = 0; i < L; ++i)
      {
        unsigned char ca = (unsigned char)(*T)[a + i];
        unsigned char cb = (unsigned char)(*T)[b + i];
        if (ca < cb)
          return true;
        if (ca > cb)
          return false;
      }
      return false;
    }
  } cmp{&st.T, best};
  auto eq = [&](int a, int b) -> bool
  {
    for (int i = 0; i < best; ++i)
      if (st.T[a + i] != st.T[b + i])
        return false;
    return true;
  };

  starts.erase(remove_if(starts.begin(), starts.end(),
                         [&](int s)
                         { return s < 0 || s + best > (int)st.T.size(); }),
               starts.end());
  sort(starts.begin(), starts.end(), cmp);
  starts.erase(unique(starts.begin(), starts.end(), eq), starts.end());

  cout << best << "\n";
  for (int s : starts)
    cout.write(&st.T[s], best), cout << '\n';
  return 0;
}