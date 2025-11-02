add_library(llracketPasses  RCO.cpp)

target_link_libraries(llracketPasses PRIVATE LLVMCore LLVMSupport)

target_include_directories(llracketPasses PRIVATE ${LLVM_INCLUDE_DIRS})