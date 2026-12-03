// Calls the rewrites make in place to another module's C++ (typed), by the address after the original's `bl` and the callee, so that the
// call trace does not expect them at the dispatcher. Each is checked by the memory comparison. One line each: {0xRETURN, 0xCALLEE},  // why
