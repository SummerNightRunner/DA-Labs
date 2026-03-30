#include <iostream> // std::cin, std::cout, std::getline
#include <vector>   // std::vector
#include <string>   // std::string, methods size(), substr()
#include <deque>    // std::deque
#include <cctype>   // std::isspace
#include <utility>  // std::pair

using namespace std;

void toLowerCase(string &s) {
  for (char &c : s) {
    if ('A' <= c && c <= 'Z')
      c = char(c - 'A' + 'a');
  }
}

vector<string> splitIntoWords(const string &line) {
  vector<string> words;
  int n = (int)line.size();
  for (int i = 0; i < n;) {
    // Пропускаем пробельные символы
    while (i < n && isspace((unsigned char)line[i]))
      i++;
    if (i >= n)
      break;

    int j = i;
    while (j < n && !isspace((unsigned char)line[j]))
      j++;
    // [i..j) — это слово
    words.push_back(line.substr(i, j - i));
    i = j;
  }
  return words;
}

vector<int> buildLPS(const vector<string> &pat) {
  int m = (int)pat.size();
  vector<int> lps(m, 0);
  int len = 0; // длина текущего совпадения
  for (int i = 1; i < m;) {
    if (pat[i] == pat[len]) {
      len++;
      lps[i] = len;
      i++;
    }
    else {
      if (len > 0)
        // Откатываемся без увеличения i
        len = lps[len - 1];
      else {
        lps[i] = 0;
        i++;
      }
    }
  }
  return lps;
}

void KMP(const vector<string> &pat, const vector<int> &lps) {
  int m = (int)pat.size();
  deque<pair<int, int>> dq; // пары (номер_строки, номер_слова) совпавших
  int j = 0;                // сколько слов шаблона совпало подряд
  int text_line = 0;        // счётчик строк текста (начиная с 1)

  string line;
  while (getline(cin, line)) {
    text_line++;
    toLowerCase(line); // перевести всю строку в lowercase

    vector<string> words = splitIntoWords(line);
    int word_idx = 0; // номер текущего слова в строке

    for (const string &orig : words) {
      word_idx++;
      const string &tok = orig; // слово из текста (в lowercase)

      // 1) Откатываем j, пока pat[j] != tok
      while (j > 0 && pat[j] != tok) {
        j = lps[j - 1];
        // После изменения j нужно оставить в deque ровно j последних пар
        while ((int)dq.size() > j)
          dq.pop_front();
      }
      // 2) Если совпало, «расширяем» цепочку
      if (pat[j] == tok) {
        dq.emplace_back(text_line, word_idx);
        j++;
      }
      // 3) Если собрали j == m, нашли полное совпадение
      if (j == m) {
        auto [ln, wn] = dq.front();
        cout << ln << ", " << wn << "\n";

        // Перекрывающий откат: j = lps[m−1]
        j = lps[j - 1];
        // Оставить в dq ровно j последних позиций
        while ((int)dq.size() > j)
          dq.pop_front();
      }
    }
    // j и dq сохраняются — это даёт возможность «склеивать»
    // совпадения через границу строк
  }
}

int main() {
  ios::sync_with_stdio(false);
  cin.tie(nullptr);

  // 1) Считываем первую строку (шаблон = sequence of words).
  string line;
  if (!getline(cin, line))
    return 0; // Если нет первой строки, выходим

  // Переводим шаблон в нижний регистр и разбиваем на слова
  toLowerCase(line);
  vector<string> pat = splitIntoWords(line);

  int m = (int)pat.size();
  if (m == 0)
    // Шаблон пуст – нечего искать
    return 0;

  // 2) Строим префикс-функцию (lps) для вектора слов pat
  vector<int> lps = buildLPS(pat);

  // 3) Ищем все вхождения в последующем тексте
  KMP(pat, lps);

  return 0;
}