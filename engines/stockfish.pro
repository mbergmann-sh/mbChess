# Builds stockfish from engines/qmake/stockfish.pro (see wrapper.pri for why it is wrapped).
include(wrapper.pri)
mbchessEngineWrapper(stockfish, simd)
