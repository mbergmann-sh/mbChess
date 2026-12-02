# Builds arasan from engines/qmake/arasan.pro (see wrapper.pri for why it is wrapped).
include(wrapper.pri)
mbchessEngineWrapper(arasan, simd)
