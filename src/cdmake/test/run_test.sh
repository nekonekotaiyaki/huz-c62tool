#!/bin/sh
# cdmake の回帰テスト。
# 期待する出力（Cnn.CDE、Cnn.LOG、Cnn.TXT、Cnn.MSF）と、cdmake の出力が一致することを確認する。
# 期待する出力は、本家のツールの結果と同じ。ただし、ツールの名前を書くところは、cdmake のものにしてある。
# 入力は Cnn.INF と data/ のダミーファイル（内容は CASES.TXT）。
#   usage: sh run_test.sh <path-to-cdmake>
# CDE の中にはファイルの更新時刻とビルド時刻が入るので、元の値に合わせて touch と --stamp で再現する。

CDMAKE=${1:-../../../bin/cdmake}
CDMAKE=$(cd "$(dirname "$CDMAKE")" && pwd)/$(basename "$CDMAKE")
cd "$(dirname "$0")" || exit 1

WORK=$(mktemp -d)
mkdir -p "$WORK/DATA"
for f in data/*; do
	cp "$f" "$WORK/DATA/$(basename "$f" | tr a-z A-Z)"		# DOS のファイル名は大文字 
done
touch -d "2026-12-11 23:03:14" "$WORK"/DATA/*

# 末尾の空行を取り除き、CR を消す 
norm() { tr -d '\r' | awk '{a[NR]=$0} END{n=NR; while(n>0 && a[n]=="") n--; for(i=1;i<=n;i++) print a[i]}'; }
# 出力のうち、リスト（CDE file list...）より前をログ、以降をリストとする 
logpart() { awk '/^CDE file list/{exit} {print}' "$1"; }
listpart() { awk '/^CDE file list/{p=1} p{print}' "$1"; }

pass=0; fail=0
for inf in C*.INF; do
	n=${inf%.INF}
	cp "$inf" "$WORK/"
	stamp="2026-12-11 23:05:22"
	[ -f "$n.CDE" ] && stamp=$(grep -a -o 'uild [0-9-]* [0-9:]*' "$n.CDE" | head -1 | cut -c6-)
	( cd "$WORK" && "$CDMAKE" --stamp "$stamp" -l -o "$n.CDE" "$inf" > "$n.OUT" 2>&1
	  "$CDMAKE" --stamp "$stamp" -l -m -o "$n.CDE" "$inf" > "$n.OUTM" 2>&1 )
	ok=1
	norm < "$n.LOG" > "$WORK/ref.log"
	logpart "$WORK/$n.OUT" | norm > "$WORK/mine.log"
	cmp -s "$WORK/ref.log" "$WORK/mine.log" || { ok=0; echo "$n: log differs"; }
	if [ -f "$n.CDE" ]; then
		cmp -s "$n.CDE" "$WORK/$n.CDE" || { ok=0; echo "$n: CDE differs"; }
		norm < "$n.TXT" > "$WORK/ref.txt";  listpart "$WORK/$n.OUT" | norm > "$WORK/mine.txt"
		cmp -s "$WORK/ref.txt" "$WORK/mine.txt" || { ok=0; echo "$n: list differs"; }
		# CDE を読み直して表示（期待する CDE と、cdmake の CDE の両方）
		for src in "$n.CDE" "$WORK/$n.CDE"; do
			"$CDMAKE" --toc "$src" | norm > "$WORK/toc.txt"
			"$CDMAKE" --toc "$src" -m | norm > "$WORK/toc.msf"
			cmp -s "$WORK/ref.txt" "$WORK/toc.txt" || { ok=0; echo "$n: --toc differs ($src)"; }
			norm < "$n.MSF" | cmp -s - "$WORK/toc.msf" || { ok=0; echo "$n: --toc -m differs ($src)"; }
		done
		norm < "$n.MSF" > "$WORK/ref.msf";  listpart "$WORK/$n.OUTM" | norm > "$WORK/mine.msf"
		cmp -s "$WORK/ref.msf" "$WORK/mine.msf" || { ok=0; echo "$n: msf list differs"; }
	elif [ -f "$WORK/$n.CDE" ]; then
		ok=0; echo "$n: CDE must not be generated"
	fi
	if [ $ok = 1 ]; then pass=$((pass+1)); else fail=$((fail+1)); fi
	rm -f "$WORK/$n.CDE"
done
echo "$pass passed, $fail failed"
rm -rf "$WORK"
[ $fail = 0 ]
