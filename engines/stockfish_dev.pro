# Builds Stockfish (dev) from engines/qmake/stockfish_dev.pro (see wrapper.pri for why it is wrapped).
include(wrapper.pri)
mbchessEngineWrapper(stockfish_dev, simd)
