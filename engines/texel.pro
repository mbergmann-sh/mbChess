# Builds texel from engines/qmake/texel.pro (see wrapper.pri for why it is wrapped).
include(wrapper.pri)
mbchessEngineWrapper(texel, simd)
