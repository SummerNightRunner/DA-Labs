#!/usr/bin/env bash
export LC_ALL=C
# Генерим N команд
N=1000000
# Подготовим массив случайных слов
declare -a WORDS
for i in {1..10000}; do
  # слово длиной 1–20 букв
  WORDS[i]=$(tr -dc 'a-z' < /dev/urandom | head -c $((RANDOM%20+1)))
done

for ((i=1; i<=N; i++)); do
  case $((i % 4)) in
    0)  # вставка
        w=${WORDS[RANDOM % ${#WORDS[@]}]}
        echo "+ $w $RANDOM"
        ;;
    1)  # удаление
        w=${WORDS[RANDOM % ${#WORDS[@]}]}
        echo "- $w"
        ;;
    2)  # поиск
        w=${WORDS[RANDOM % ${#WORDS[@]}]}
        echo "$w"
        ;;
    3)  # периодически сохраняем/загружаем
        if (( i % 1000 == 0 )); then
          echo "! Save dump.bin"
          echo "! Load dump.bin"
        else
          w=${WORDS[RANDOM % ${#WORDS[@]}]}
          echo "$w"
        fi
        ;;
  esac
done > input.txt
