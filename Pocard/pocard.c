#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <math.h>
#include <string.h>

#define MAX_PLAYERS 6
#define DECK_SIZE 52

// 1. 데이터 구조 정의
typedef enum { CLOVER, HEART, DIAMOND, SPADE } Suit;

typedef struct {
    int original_rank;
    unsigned long long encrypted_data; // 가교 암호화 상태 시뮬레이션
} CryptoCard;

typedef struct {
    int id;
    char name[20];
    int points;           // 입장료 전용 (시작 5점)
    int hand_ranks[2];    // 복호화된 카드 숫자
    int total_game_score; // 누적 점수
    int is_active;
    int key;              // 개인용 비밀 자물쇠(키)
    float round_res;
} Player;

int card_drawn[DECK_SIZE] = { 0 }; // 카드 중복 선택 방지

// 2. 가교 암호화/복호화 시뮬레이션 (XOR 가교성 활용)
int64_t gcd(int64_t a, int64_t b) {
    if (b == 0) return a;
    return gcd(b, a % b);
}

int64_t modInverse(int64_t e, int64_t phi) {
    int64_t t = 0, newt = 1;
    int64_t r = phi, newr = e;

    while (newr != 0) {
        int64_t quotient = r / newr;

        int64_t temp_t = t;
        t = newt;
        newt = temp_t - quotient * newt;

        int64_t temp_r = r;
        r = newr;
        newr = temp_r - quotient * newr;
    }

    if (r > 1) return -1;
    if (t < 0) t = t + phi;

    return t;
}

int64_t modPow_LtoR(int64_t base, int64_t exp, int64_t mod) {
    if (mod == 1) return 0;

    int64_t result = 1;
    base = base % mod;

    // 1. 지수(exp)의 최상위 비트(MSB) 위치 찾기
    int msb = -1;
    for (int i = 63; i >= 0; i--) {
        if ((exp >> i) & 1) {
            msb = i;
            break;
        }
    }

    // 2. Left-to-Right 연산 수행 (MSB -> LSB)
    for (int i = msb; i >= 0; i--) {
        // [Square] 단계: 매 반복마다 현재 결과를 제곱
        result = (result * result) % mod;

        // [Multiply] 단계: 현재 비트가 1일 때만 base를 곱함
        if ((exp >> i) & 1) {
            result = (result * base) % mod;
        }
    }

    return result;
}

unsigned long long encrypt_decrypt(unsigned long long data, int key) {
    return modPow_LtoR(data, (unsigned long long)key, 667);
}

// 3. 덱 초기화
void init_deck(CryptoCard deck[]) {
    for (int i = 0; i < DECK_SIZE; i++) {
        deck[i].original_rank = (i % 13) + 1;
        deck[i].encrypted_data = (unsigned long long)deck[i].original_rank;
        card_drawn[i] = 0;
    }
}

// 4. SRA 기반 다중 암호화 및 협력 셔플
void sra_collaborative_shuffle(CryptoCard deck[], Player players[], int num_players) {
    printf("\n--- [ SRA 암호화 및 셔플 단계 ] ---\n");
    for (int p = 0; p < num_players; p++) {
        printf("[%s]님의 비밀 시드 입력: ", players[p].name);
        int seed;
        scanf("%d", &seed);
        // 입력받은 비밀 시드와 시간을 통해 개인키 생성
        players[p].key = seed + (int)time(NULL);

        // 전체 덱 암호화 및 셔플
        srand((unsigned int)players[p].key);
        for (int i = 0; i < DECK_SIZE; i++) {
            deck[i].encrypted_data = encrypt_decrypt(deck[i].encrypted_data, players[p].key);
        }
        for (int i = DECK_SIZE - 1; i > 0; i--) {
            int j = rand() % (i + 1);
            CryptoCard temp = deck[i];
            deck[i] = deck[j];
            deck[j] = temp;
        }
        printf(">> [%s]님이 덱을 자신의 자물쇠로 잠그고 섞었습니다.\n", players[p].name);
    }
}

// 5. 공정 배분 및 부분 복호화
void sra_distribute_fairly(CryptoCard deck[], Player players[], int num_players, int target_idx, int slot) {
    int choice;
    while (1) {
        printf("[%s]님, 가져갈 카드 위치 선택 (0-51): ", players[target_idx].name);
        scanf("%d", &choice);
        if (choice >= 0 && choice < DECK_SIZE && !card_drawn[choice]) {
            card_drawn[choice] = 1;
            break;
        }
        printf(">> 잘못된 선택이거나 이미 사용된 카드입니다.\n");
    }

    unsigned long long data = deck[choice].encrypted_data;
    // 선택된 카드를 본인을 제외한 모든 사람이 한 번씩 복호화
    for (int p = 0; p < num_players; p++) {
        if (p == target_idx) continue;
        data = encrypt_decrypt(data, players[p].key);
    }
    // 마지막으로 본인이 복호화하여 내용 확인
    players[target_idx].hand_ranks[slot] = (int)(encrypt_decrypt(data, players[target_idx].key) % 13) + 1;
    printf("[%s]님, 가져간 카드: [%d]\n", players[target_idx].name, players[target_idx].hand_ranks[slot]);
}

// 6. 결과 계산
float calculate_result(int round_num, int hand[], int ref_val) {
    int sum = hand[0] + hand[1];
    if (round_num == 2) return (float)-abs(sum - ref_val);
    if (round_num == 6) return (float)-(sum % (ref_val == 0 ? 1 : ref_val));
    return (float)abs(sum - ref_val);
}

// 7. 실시간 점수판
void display_leaderboard(Player players[], int num_players, int round) {
    printf("\n==========================================\n");
    printf("   🏆 제 %d 라운드 종료 후 실시간 순위 🏆   \n", round);
    printf("------------------------------------------\n");
    printf("  닉네임          누적 점수      남은 포인트\n");
    printf("------------------------------------------\n");
    for (int i = 0; i < num_players; i++) {
        printf("  %-14s %5d 점      %5d 점\n",
            players[i].name, players[i].total_game_score, players[i].points);
    }
    printf("==========================================\n");
}

int main() {
    CryptoCard deck[DECK_SIZE];
    Player players[MAX_PLAYERS];
    int num_players;

    printf("참여 인원수 (2~6): ");
    scanf("%d", &num_players);
    if (num_players < 2) num_players = 2;
    if (num_players > 6) num_players = 6;

    for (int i = 0; i < num_players; i++) {
        players[i].id = i + 1;
        printf("P%d 닉네임: ", i + 1);
        scanf("%s", players[i].name);
        players[i].points = 5;
        players[i].total_game_score = 0;
    }

    for (int r = 1; r <= 7; r++) {
        printf("\n========== [ 제 %d 라운드 시작 ] ==========\n", r);
        if (r == 1 || r == 5) {
            init_deck(deck);
            sra_collaborative_shuffle(deck, players, num_players);
        }

        // 기준 카드 결정 (0번 인덱스 자동 선택)
        int ref_idx = 0;
        while (card_drawn[ref_idx]) ref_idx++;
        card_drawn[ref_idx] = 1;
        int ref_val = deck[ref_idx].original_rank;
        printf("기준 카드 숫자: [%d] (위치: %d)\n", ref_val, ref_idx);

        int active_count = 0;
        int active_indices[MAX_PLAYERS];

        for (int i = 0; i < num_players; i++) {
            if (players[i].points <= 0) {
                players[i].is_active = 0;
                continue;
            }
            int choice;

            printf("[%s]님 참여? (1:참여, 0:포기 / 잔여 %d점): ", players[i].name, players[i].points);
            scanf("%d", &choice);
            if (choice == 1) {
                players[i].points--;
                players[i].is_active = 1;
                active_indices[active_count++] = i;
            }
            else players[i].is_active = 0;
        }

        // 카드 분배 (SRA 방식)
        for (int i = 0; i < active_count; i++) {
            int p_idx = active_indices[i];
            sra_distribute_fairly(deck, players, num_players, p_idx, 0);
            sra_distribute_fairly(deck, players, num_players, p_idx, 1);
            players[p_idx].round_res = calculate_result(r, players[p_idx].hand_ranks, ref_val);
            if (r != 4) printf(">> 확인된 카드: %d, %d\n", players[p_idx].hand_ranks[0], players[p_idx].hand_ranks[1]);
        }

        if (active_count == 0) continue;

        // 정렬 및 점수 부여
        for (int i = 0; i < active_count - 1; i++) {
            for (int j = 0; j < active_count - i - 1; j++) {
                if (players[active_indices[j]].round_res > players[active_indices[j + 1]].round_res) {
                    int temp = active_indices[j];
                    active_indices[j] = active_indices[j + 1];
                    active_indices[j + 1] = temp;
                }
            }
        }

        int scores[] = { 50, 30, 20 };
        for (int i = 0; i < active_count && i < 3; i++) {
            players[active_indices[i]].total_game_score += scores[i];
            printf(">> %d등: [%s] (+%d점)\n", i + 1, players[active_indices[i]].name, scores[i]);
        }
        display_leaderboard(players, num_players, r);
    }

    // 최종 우승자
    int win_idx = 0, max_s = -1;
    printf("\n--- 최종 시상식 ---\n");
    for (int i = 0; i < num_players; i++) {
        if (players[i].total_game_score > max_s) {
            max_s = players[i].total_game_score;
            win_idx = i;
        }
    }
    printf("🏆 최종 우승: [%s] 님 (%d점) 🏆\n", players[win_idx].name, max_s);

    return 0;
}