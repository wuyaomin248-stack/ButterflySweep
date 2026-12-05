#ifndef BUTTERFLY_SWEEP_TARGETS_H
#define BUTTERFLY_SWEEP_TARGETS_H
#include <stdint.h>
#include <stddef.h>
/* Default game data from TDPet + TDEnemy.GetBasePetId; see targets.json.
 * The live catalog may replace this seed through cabbird.config. */
#define SWEEP_MAX_TARGETS 64u
#define SWEEP_TARGET_NAME_SIZE 160u
typedef struct SweepTarget { int32_t config_id, pet_id; unsigned family; char name[SWEEP_TARGET_NAME_SIZE]; } SweepTarget;
typedef struct SweepCatalog { size_t count; SweepTarget targets[SWEEP_MAX_TARGETS]; } SweepCatalog;
static const SweepTarget sweep_targets[] = {
    {310014, 500043, 1u, "\xe5\xb0\x8f\xe6\xb5\xae\xe8\x9d\xb6"},
    {310015, 500044, 1u, "\xe6\xb5\xae\xe8\x9d\xb6"},
    {310016, 500045, 1u, "\xe5\xb9\xbb\xe8\x9d\xb6"},
    {310857, 500573, 2u, "\xe5\xb0\x8f\xe5\xa4\x9c\xe8\x9d\xa0"},
    {310858, 500574, 2u, "\xe5\xa4\x9c\xe8\x9d\xa0"},
    {310859, 500575, 2u, "\xe5\xbd\xb1\xe8\x9d\xa0"},
};
#define SWEEP_TARGET_COUNT (sizeof(sweep_targets)/sizeof(sweep_targets[0]))
static const SweepTarget *sweep_target(const SweepCatalog *catalog,int32_t config) {
    if(!catalog || catalog->count>SWEEP_MAX_TARGETS)return NULL;
    for(size_t i=0;i<catalog->count;++i)
        if(catalog->targets[i].config_id==config)return &catalog->targets[i];
    return NULL;
}
static void sweep_catalog_defaults(SweepCatalog *catalog) {
    catalog->count=SWEEP_TARGET_COUNT;
    for(size_t i=0;i<SWEEP_TARGET_COUNT;++i)catalog->targets[i]=sweep_targets[i];
}
#endif
