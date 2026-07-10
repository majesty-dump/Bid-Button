#include "nvm_config.h"

static nvm_desc_t nvm_desc = {
    .namespace_name = NVM_NAMESPACE,
};

nvm_ctx_t g_nvm_ctx = {
    .config = {
        .desc = &nvm_desc,
    },
    .state = {
        .initialized = false,
        .handle = 0,
    },
};
