/* A projectile in flight as one record: NtShot holds one iteration of update_projectiles, and each
   behaviour (special kinds, hostile kinds, slash, hits, bouncing...) is a function of an ammo_*.inc file.
   Each returns true when the projectile is finished for this tick.
   Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

typedef struct NtShot {
    NtGame *game;
    NtGameProjectile *p;
    size_t i;
    float nx;
    float ny;
    float old_speed;
    float new_speed;
    float distance;
    const float *extent;
    unsigned sample;
    unsigned samples;
} NtShot;

/* Big Dog missile: its own mask. */
static const float nt_bigdog_missile_extent[4] = {8.0f, 7.0f, 4.0f, 3.0f};
