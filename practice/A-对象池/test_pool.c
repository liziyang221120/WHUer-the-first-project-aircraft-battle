#include <assert.h>
#include <stdio.h>
#include "pool.h"

int main(void)
{
    Pools pools;
    PoolInit(&pools);

    /* 连续取，应该依次拿到 0 1 2 3，第 5 次满池返回 -1 */
    for (int i = 0; i < BULLET_CAP; i++) {
        assert(PoolTakeBullet(&pools) == i);
    }
    assert(PoolTakeBullet(&pools) == NO_SLOT);

    /* 标记下标 1 待回收：帧末之前仍借不到 */
    pools.bullets[1].pending = 1;
    assert(PoolTakeBullet(&pools) == NO_SLOT);
    PoolEndFrame(&pools);
    PoolEndFrame(&pools);   /* 连续两次，验证同一格只回收一次 */
    assert(PoolTakeBullet(&pools) == 1);
    assert(PoolTakeBullet(&pools) == NO_SLOT);
    puts("Bullet pool OK");

    /* 敌机池跑同样的测试 */
    PoolInit(&pools);
    for (int i = 0; i < ENEMY_CAP; i++) {
        assert(PoolTakeEnemy(&pools) == i);
    }
    assert(PoolTakeEnemy(&pools) == NO_SLOT);
    pools.enemies[1].pending = 1;
    assert(PoolTakeEnemy(&pools) == NO_SLOT);
    PoolEndFrame(&pools);
    PoolEndFrame(&pools);
    assert(PoolTakeEnemy(&pools) == 1);
    assert(PoolTakeEnemy(&pools) == NO_SLOT);
    puts("Enemy pool OK");

    return 0;
}
