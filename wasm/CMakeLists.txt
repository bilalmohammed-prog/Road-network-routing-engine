add_executable(routing_wasm bindings.cpp)
target_link_libraries(routing_wasm PRIVATE demo routing_options)
set_target_properties(routing_wasm PROPERTIES OUTPUT_NAME routing)
target_link_options(routing_wasm PRIVATE
  -sMODULARIZE
  -sEXPORT_NAME=createRoutingModule
  -sENVIRONMENT=web
  -sALLOW_MEMORY_GROWTH
  -sFORCE_FILESYSTEM
  -sEXPORTED_RUNTIME_METHODS=ccall,FS)
