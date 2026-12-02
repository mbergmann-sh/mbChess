# Builds patricia from engines/qmake/patricia.pro (see wrapper.pri for why it is wrapped).
include(wrapper.pri)
mbchessEngineWrapper(patricia, simd)
