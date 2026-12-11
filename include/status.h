#ifndef STATUS_H
#define STATUS_H

#include "index.h"

int build_head_map(Index *head_map);
int build_index_map(Index *index_map);
int build_working_tree(Index *working_map);
int cmd_status(void);

#endif