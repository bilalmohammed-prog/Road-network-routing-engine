# Flags for our own targets only; dependencies are not built with them.
add_library(routing_options INTERFACE)
target_compile_options(routing_options INTERFACE
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
  $<$<BOOL:${ROUTING_WERROR}>:-Werror>)

if(ROUTING_SANITIZE)
  # Global so that GoogleTest is instrumented consistently with our code.
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all
                      -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()
