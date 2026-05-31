#ifndef STORAGE_H
#define STORAGE_H

#include "models.h"

int storage_load(HospitalSystem *system);
int storage_save(const HospitalSystem *system);

#endif
