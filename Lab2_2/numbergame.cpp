#include <iostream>
#include <vector>

using namespace std;

int main()
{
  ios::sync_with_stdio(false);
  cin.tie(nullptr);

  int n;
  if (!(cin >> n))
    return 0;

  if (n <= 1)
  {
    cout << 0 << "\n\n";
    return 0;
  }

  vector<long long> dp(n + 1, 0);
  vector<int> prev(n + 1, 0);

  for (int i = 2; i <= n; ++i)
  {
    long long best = dp[i - 1] + i;
    int bestPrev = i - 1;

    if ((i % 2) == 0)
    {
      long long cand = dp[i / 2] + i;
      if (cand < best)
      {
        best = cand;
        bestPrev = i / 2;
      }
    }
    if ((i % 3) == 0)
    {
      long long cand = dp[i / 3] + i;
      if (cand < best)
      {
        best = cand;
        bestPrev = i / 3;
      }
    }

    dp[i] = best;
    prev[i] = bestPrev;
  }

  cout << dp[n] << "\n";

  int v = n;
  bool first = true;
  while (v != 1)
  {
    int u = prev[v];
    if (!first)
      cout << ' ';
    first = false;

    if (u == v - 1)
      cout << "-1";
    else if ((v % 2 == 0) && u == v / 2)
      cout << "/2";
    else if ((v % 3 == 0) && u == v / 3)
      cout << "/3";
    v = u;
  }
  cout << "\n";
  return 0;
}