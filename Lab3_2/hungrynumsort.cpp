#include <iostream>
#include <vector>
#include <algorithm>
using namespace std;

int main()
{
  ios::sync_with_stdio(false);
  cin.tie(nullptr);

  int N;
  if (!(cin >> N))
    return 0;
  vector<int> a(N);
  long long c1 = 0, c2 = 0, c3 = 0;
  for (int i = 0; i < N; ++i)
  {
    cin >> a[i];
    if (a[i] == 1)
      ++c1;
    else if (a[i] == 2)
      ++c2;
    else
      ++c3;
  }

  long long mis[4][4] = {};
  for (int i = 0; i < N; ++i)
  {
    int val = a[i];
    int zone;
    if (i < c1)
      zone = 1;
    else if (i < c1 + c2)
      zone = 2;
    else
      zone = 3;
    mis[val][zone]++;
  }

  long long s12 = min(mis[1][2], mis[2][1]);
  long long s13 = min(mis[1][3], mis[3][1]);
  long long s23 = min(mis[2][3], mis[3][2]);
  long long ans = s12 + s13 + s23;

  long long total_mis =
      mis[1][2] + mis[1][3] +
      mis[2][1] + mis[2][3] +
      mis[3][1] + mis[3][2];

  long long left = total_mis - 2 * (s12 + s13 + s23);
  ans += 2 * (left / 3);

  cout << ans << '\n';
  return 0;
}