"""복도 강화학습 퍼즐의 기준 계산 (문서 검증용, 게임 코드 아님).

상태 = (위치, 남은 걸음). 위치 0=시작, 1=발판, 2=출구(종료). 행동 0=왼쪽, 1=오른쪽.
시작에서 왼쪽은 벽이라 제자리. 한 판 최대 5걸음, 할인 없음(gamma=1).
실행: python3 docs/design/scripts/corridor_q.py
"""
import random

H = 5


def step(pos, a):
    nxt = max(0, pos - 1) if a == 0 else pos + 1
    return nxt, nxt == 2


def r_original(s, s2):
    return 1.0 if s2 == 1 and s != 1 else 0.0


def r_exit_bonus(s, s2, x=2.0):
    return r_original(s, s2) + (x if s2 == 2 else 0.0)


def r_potential(s, s2, x=1.0, cost=0.1):
    # 발판 보상을 퍼텐셜 차이로: 들어서면 +1, 발판에서 나가 시작으로 가면 -1
    phi = {0: 0.0, 1: 1.0, 2: 1.0}
    return (phi[s2] - phi[s]) + (x if s2 == 2 else 0.0) - cost


def exact_values(reward):
    """모든 걸음 순서를 따져 각 정책의 수익과 최적 수익을 구한다."""
    best = None
    for seq in range(2 ** H):
        pos, total, path = 0, 0.0, [0]
        for t in range(H):
            a = (seq >> t) & 1
            nxt, done = step(pos, a)
            total += reward(pos, nxt)
            pos = nxt
            path.append(pos)
            if done:
                break
        if best is None or total > best[0] + 1e-12:
            best = (total, path)
    return best


def q_learning(reward, seed, episodes=300, alpha=0.5, eps=0.2):
    rng = random.Random(seed)
    Q = {(p, k): [0.0, 0.0] for p in (0, 1) for k in range(1, H + 1)}

    def greedy(q):
        return rng.randrange(2) if q[0] == q[1] else (0 if q[0] > q[1] else 1)

    for _ in range(episodes):
        pos = 0
        for k in range(H, 0, -1):
            q = Q[(pos, k)]
            a = rng.randrange(2) if rng.random() < eps else greedy(q)
            nxt, done = step(pos, a)
            r = reward(pos, nxt)
            target = r if (done or k == 1) else r + max(Q[(nxt, k - 1)])
            q[a] += alpha * (target - q[a])
            pos = nxt
            if done:
                break
    # 탐색 없이 평가
    pos, total, escaped, path = 0, 0.0, False, [0]
    for k in range(H, 0, -1):
        q = Q[(pos, k)]
        a = 0 if q[0] > q[1] else 1  # 동률이면 오른쪽
        nxt, done = step(pos, a)
        total += reward(pos, nxt)
        pos = nxt
        path.append(pos)
        if done:
            escaped = True
            break
    return escaped, total, tuple(path)


if __name__ == "__main__":
    for name, rf in [("원래 보상", r_original), ("출구 +2", r_exit_bonus), ("퍼텐셜+출구1-걸음0.1", r_potential)]:
        best = exact_values(rf)
        runs = [q_learning(rf, seed) for seed in range(20)]
        rate = sum(e for e, _, _ in runs) / len(runs)
        mean = sum(t for _, t, _ in runs) / len(runs)
        print(f"{name}: 최적 수익 {best[0]:.2f} 경로 {best[1]} | Q학습 20시드 탈출률 {rate:.2f}, 평균 수익 {mean:.2f}")
        paths = {}
        for _, _, p in runs:
            paths[p] = paths.get(p, 0) + 1
        for p, n in sorted(paths.items(), key=lambda kv: -kv[1]):
            print(f"    궤적 {list(p)}  걸음 {len(p) - 1}  시드 {n}개")
