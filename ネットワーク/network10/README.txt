ネットワークシステム　第10回
Boost.Asioによる非同期I/O：少ないスレッドで複数の通信待ちを扱う

【第10回の考え方】
第7回：1接続ごとに1スレッドを作るチャットサーバ
第9回：接続数とtopの#TH・MEM、mutexによる待ちを観察
第10回：通信待ちをイベントとして登録し、接続数だけスレッドを増やさない
Boost.AsioはOSごとのI/Oイベント機構（macOS kqueue、Linux epoll、
Windows IOCP等）を共通APIから使うためのライブラリ。
数万接続を扱える設計は可能だが保証値ではなく、OSの上限、
ソケット・バッファのメモリ、通信量、処理内容によって変わる。
mutexの排他制御と通信待ちの非同期化は別の問題。
非同期I/OにするだけでCPU計算が速くなるわけではない。

【今回の配布物】
chat-server10-asio.cpp    非同期チャットサーバ（第9回と同じJOIN/SAY/MSG）
run-load10.py             第9回クライアントを複数起動して比較用ログを収集
timer-sync.cpp            タイマー同期版（復習・任意）
timer-async.cpp           タイマー非同期版（復習・任意）
build.sh                  3プログラム＋第9回クライアントのビルド
README.txt                この説明

【事前準備】
Boost.Asioのヘッダーが必要です。Macに必ず入っているとは限りません。
Homebrewが入っている場合：brew install boost
確認：ls /opt/homebrew/include/boost/asio.hpp
または ls /usr/local/include/boost/asio.hpp
※この教材はBoostを自動インストールしません。
Boostの場所が特殊な場合：BOOST_INCLUDE_DIR=/path/to/include sh build.sh
ネットワークシステムのnetwork09/ディレクトリも残しておいてください。

【コンパイル】
cd network10
sh build.sh
→ chat-server10-asio, chat-client10, timer-sync, timer-async を作る
chat-client10は第9回chat-client09.cppをそのままコンパイルしたもの。
第9回の元ソース・実行ファイル・測定ログは変更しません。

【実験1：第9回のスレッド型サーバ】
端末A（network10から）：
  ../../network09/chat-server09 0
※追加sleepなし（0ms）。第9回のmutex待機実験B（10ms）とは区別。
端末B：
  python3 run-load10.py threads 1 1 --hold 5
  python3 run-load10.py threads 4 1 --hold 5
  python3 run-load10.py threads 8 1 --hold 5
端末C：
  pgrep -fl chat-server09
  top -pid PID
サーバの#TH・MEM・%CPUを各条件で記録。

【実験2：Boost.Asioの非同期サーバ】
端末Aで前のサーバをCtrl+Cで止めてから：
  ./chat-server10-asio
端末B：
  python3 run-load10.py asio 1 1 --hold 5
  python3 run-load10.py asio 4 1 --hold 5
  python3 run-load10.py asio 8 1 --hold 5
端末C：
  pgrep -fl chat-server10-asio
  top -pid PID
両方のサーバとも127.0.0.1:8081を使用するので、同時起動しない。

【ログ】
results10/all-summary.csv
run,server,clients,says_per_client,attempted,success,failed,
avg_rtt_ms,p95_rtt_ms,elapsed_ms,throughput_req_s
1試行ごとにresults10/日時_条件_nX_rY/summary.csvと
client-log-load*.csv、console-load*.txtを保存。
run-load10.pyは別途起動したサーバを変更しない。
第9回クライアントが持つ内部条件ラベルA/Bを、
threads/asioのログを分ける用途に使用している。

【topで見るもの】
#TH：サーバ全体のスレッド数。第9回サーバは1接続1スレッド。
MEM：macOS topのプロセスメモリ指標。スタック予約量やRSSとは別。
%CPU：CPU使用率。通信待ちだけなら低い可能性がある。
※各クライアントは別プロセス。必ず「サーバのPID」のtopを読む。
※--hold 5はJOIN完了後の接続を5秒保持。SAY応答時間に含めない。

【比較の考え方】
スレッド型：サーバの#THは接続数におおむね比例して増える。
非同期型：io.run()を1スレッドで行う本教材では、接続ごとに
専用スレッドを作らないため、#THは増えにくい。
OSやライブラリの補助スレッドにより、topの#THが厳密に1とは限らない。
MEMは接続数・利用状況で変わるため減少量を断定しない。
非同期方式が常に応答時間で勝るとも限らない。
両サーバの実装が完全同一ではないため性能差の全要因は断定できない。
今回はスレッド数とメモリ利用の傾向を優先して観察する。

【タイマー比較（任意・導入用）】
  ./timer-sync  （3つを順にwait：合計約3.5秒）
  ./timer-async （3つをasync_waitで登録：約1.5秒）
同期版も待機ごとに3スレッドを使えば待ちを重ねられる。
タイマーだけの比較ではスレッド削減を証明できないため、
本実習では実際の通信サーバでも比較する。

【発展課題】
1. 8接続→20接続で#TH・MEMの傾向を調べる。
2. 同じ接続数でSAY回数を増やし、処理件数/秒も見る。
3. イベント完了ハンドラで重い処理をしたときの影響を考える。

【安全・制約】
自分のMacのlocalhost:8081のみ。共有サーバや公開APIに負荷をかけない。
基本は1・4・8接続、各1回のSAY、--hold 5。
run-load10.pyの上限は20クライアント・各20 SAY（合計400 SAY）とする。\n大量接続ではOSのファイル記述子数上限やメモリが問題となる。
数万接続の実施は授業で要求しない。
非同期サーバには送信キュー上限があり、遅い受信者は切断される場合がある。
ソースは教材用で、本番システム向けのセキュリティ対策を備えたものではない。

【参考：Boost.Asio公式】
https://www.boost.org/latest/doc/html/boost_asio/overview/core/async.html
https://www.boost.org/latest/doc/html/boost_asio/overview/implementation.html
https://www.boost.org/latest/doc/html/boost_asio/overview/basics.html
