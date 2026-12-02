# Downloads the neural network of Stockfish (dev) once into the build folder, where
# qmake/stockfish_dev.pro embeds it into the program. The name is read from
# EvalFileDefaultName in stockfish-dev/src/evaluate.h, so updating the sources with
# tools/update-stockfish-dev.py needs no change here. If both Stockfish versions use the
# same network, the file is simply there already.
include(engine.pri)

TEMPLATE = aux
QMAKE_EXTRA_TARGETS += first

include(stockfish-dev/stockfish_dev_net.pri)
isEmpty(SFDEV_NET): error("Stockfish (dev): EvalFileDefaultName nicht gefunden in stockfish-dev/src/evaluate.h")
mbchessDownload(stockfish_dev_net, $$OUT_PWD/$$SFDEV_NET, \
    https://tests.stockfishchess.org/api/nn/$$SFDEV_NET, \
    https://github.com/official-stockfish/networks/raw/master/$$SFDEV_NET)
