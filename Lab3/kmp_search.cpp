#include <iostream>   // std::cin, std::cout, std::getline
#include <vector>     // std::vector
#include <string>     // std::string, методы .size(), .substr()
#include <deque>      // std::deque
#include <cctype>     // std::isspace
#include <utility>    // std::pair
using namespace std;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // 1) Считываем первую строку (паттерн):
    string line;
    if (!getline(cin, line))
        return 0;

    // Разбиваем её на слова (переводим в lowercase) и сохраняем в pat[]
    vector<string> pat;
    {
        int n = (int)line.size();
        for (int i = 0; i < n; ) {
            // Пропускаем любые whitespace
            while (i < n && isspace((unsigned char)line[i]))
                i++;
            if (i >= n) break;

            // Находим конец текущего слова
            int j = i;
            while (j < n && !isspace((unsigned char)line[j]))
                j++;
            string w = line.substr(i, j - i);
            // Переводим в нижний регистр
            for (char &c : w) {
                if ('A' <= c && c <= 'Z')
                    c = char(c - 'A' + 'a');
            }
            pat.push_back(std::move(w));
            i = j;
        }
    }

    int m = (int)pat.size();
    if (m == 0) {
        return 0;
    }

    // 2) Строим lps-массив (префикс-функцию) для pat[]
    vector<int> lps(m, 0);
    for (int i = 1, len = 0; i < m; ) {
        if (pat[i] == pat[len]) {
            len++;
            lps[i] = len;
            i++;
        } else {
            if (len > 0) {
                len = lps[len - 1];
                // i не увеличиваем, потому что сравниваем с новым len
            } else {
                lps[i] = 0;
                i++;
            }
        }
    }

    // 3) «Скользящий» KMP-по-словам для всего оставшегося текста
    deque<pair<int,int>> dq; // будем хранить (номер_строки, номер_слова) для matched
    int j = 0;               // сколько слов паттерна уже совпало подряд
    int text_line = 0;       // счётчик строк в тексте (после первой)

    // Считываем строку за строкой из cin, пока не EOF
    while (getline(cin, line)) {
        text_line++;
        int line_len = (int)line.size();
        int word_idx = 0;   // номер слова внутри текущей строки

        // Парсим все слова в этой строке
        for (int i = 0; i < line_len; ) {
            // Пропускаем whitespace
            while (i < line_len && isspace((unsigned char)line[i]))
                i++;
            if (i >= line_len) 
                break;

            int start = i;
            while (i < line_len && !isspace((unsigned char)line[i]))
                i++;
            int end = i;
            word_idx++;

            // «tok» — текущее слово в нижнем регистре
            string tok = line.substr(start, end - start);
            for (char &c : tok) {
                if ('A' <= c && c <= 'Z')
                    c = char(c - 'A' + 'a');
            }

            // ======== KMP — шаг «по слову» ========
            // 1) Откат по lps, пока pat[j] != tok
            while (j > 0 && pat[j] != tok) {
                j = lps[j - 1];
                // После j = lps[j−1] нужно в dq оставить *последние* j элементов
                while ((int)dq.size() > j) {
                    dq.pop_front();
                }
            }
            // 2) Если теперь pat[j] == tok, «расширяем» совпадение
            if (pat[j] == tok) {
                dq.emplace_back(text_line, word_idx);
                j++;
            }
            // 3) Если j == m — полный матч
            if (j == m) {
                auto [ln, wn] = dq.front();
                cout << ln << ", " << wn << "\n";

                // Переходим в состояние j = lps[m−1]
                j = lps[j - 1];
                // Оставляем в dq только последние j элементов
                while ((int)dq.size() > j) {
                    dq.pop_front();
                }
            }
            // ======== Конец KMP-шага ========
        }
        // j и dq сохраняются — это даёт возможность «склеивать»
        // совпадения, переходя из этой строки в следующую.
    }

    return 0;
}