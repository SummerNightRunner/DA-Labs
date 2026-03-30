#include <iostream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <functional>
using namespace std;

struct Entry
{
  string word;
  int freq;
};

void lsdRadixSortEntries(vector<Entry> &arr, const function<string(const Entry &)> &keyFunc)
{
  if (arr.empty())
    return;

  string firstKey = keyFunc(arr[0]);
  int keyLen = firstKey.size();
  const int RADIX = 256;

  vector<pair<string, Entry>> padArr;
  padArr.reserve(arr.size());
  for (auto &e : arr)
  {
    string key = keyFunc(e);
    padArr.push_back({key, e});
  }

  for (int pos = keyLen - 1; pos >= 0; pos--)
  {
    vector<int> count(RADIX + 1, 0);

    for (size_t i = 0; i < padArr.size(); i++)
    {
      unsigned char ch = padArr[i].first[pos];
      count[ch + 1]++;
    }

    for (int r = 0; r < RADIX; r++)
      count[r + 1] += count[r];

    vector<pair<string, Entry>> aux(padArr.size());
    for (size_t i = 0; i < padArr.size(); i++)
    {
      unsigned char ch = padArr[i].first[pos];
      aux[count[ch]++] = padArr[i];
    }

    padArr.swap(aux);
  }

  for (size_t i = 0; i < arr.size(); i++)
  {
    arr[i] = padArr[i].second;
  }
}

vector<string> topKFrequent(vector<string> &words, int k)
{
  unordered_map<string, int> freqMap;
  for (const string &word : words)
    freqMap[word]++;

  vector<Entry> entries;
  for (auto &p : freqMap)
  {
    entries.push_back({p.first, p.second});
  }

  if (entries.empty())
    return {};

  int maxFreq = 0;
  for (auto &e : entries)
    maxFreq = max(maxFreq, e.freq);

  int maxWordLen = 0;
  for (auto &e : entries)
    maxWordLen = max(maxWordLen, (int)e.word.size());

  auto wordKeyFunc = [maxWordLen](const Entry &e) -> string
  {
    return e.word + string(maxWordLen - e.word.size(), '\0');
  };
  lsdRadixSortEntries(entries, wordKeyFunc);

  int width = 0;
  int tmp = maxFreq;
  while (tmp > 0)
  {
    width++;
    tmp /= 10;
  }
  if (width == 0)
    width = 1;

  auto freqKeyFunc = [maxFreq, width](const Entry &e) -> string
  {
    int transformed = maxFreq - e.freq;
    string s = to_string(transformed);
    if ((int)s.size() < width)
      s = string(width - s.size(), '0') + s;
    return s;
  };
  lsdRadixSortEntries(entries, freqKeyFunc);

  vector<string> result;
  for (int i = 0; i < k && i < (int)entries.size(); i++)
  {
    result.push_back(entries[i].word);
  }
  return result;
}