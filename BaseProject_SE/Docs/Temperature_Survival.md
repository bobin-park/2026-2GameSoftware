# 체온 생존 시스템

> **향후 기획 연동 (2026-09-28, 미구현):** [초기 게임 기획서 8.5~8.8절](Initial_Game_Design.md)의 동물 주민 호감도 100 패시브를 참조한다. 곰은 무보호 겨울 체온 하강 속도 감소, 부엉이는 야간 위험 체온 HP 피해 감소, 박쥐는 기후 약초 지속 시간 증가를 부여하는 초안이다. 기존 장비 보호·정상 체온 복귀가 우선하며 물리 피해 감소는 체온 피해에 적용하지 않는다. 아래 수치는 현재 구현 기준이며 이번 개정으로 코드나 수치를 변경하지 않았다.

첫 레벨 StatComponent가 체온과 누적 소수 피해를 소유한다. 기본 체온 37°C는 게임용 수치이며 기린의 실제 생리나 의료 기준을 표현하지 않는다. 기존 튜토리얼의 플레이 규칙은 변경하지 않는다.

## 책임과 호출 순서

GameManager가 달력을 한 번만 진행한다. FirstLevel 고정 업데이트는 TimeWeatherManager::State()를 읽어 StatComponent::UpdateTemperature(seconds, climate, heatProtected, coldProtected)에 전달한다. StatComponent는 싱글톤·인벤토리·렌더러를 직접 참조하지 않으며 날씨 스냅샷과 보호 여부만 받는다.

1. 일시정지/사망 대기면 체온 처리 생략.
2. 현재 기후와 Inventory 보호 여부로 체온 및 HP 처리.
3. 기존 Inventory::UpdateProtection으로 계절 용품 마모 처리. 이 단계에서 파손된 용품은 다음 고정 업데이트부터 보호되지 않는다.
4. HP 0이면 기존 사망 대기 2초 진입, 이동/목 행동 취소, 이후 마을에서 HP와 체온 회복.
5. 살아 있으면 기존 이동·상호작용·전투 진행.

## 기본 밸런스

StatComponent.cpp 상단 상수에서 조정한다. 시간 단위는 실제 게임 업데이트 초다.

| 상태 | 조건 | 변화 |
|---|---|---|
| 폭염 노출 | 여름 + HeatWave + 외기 30°C 이상 + 열 보호 없음 | +0.2°C/초 |
| 혹한 노출 | 겨울 + SevereCold + 외기 0°C 이하 + 냉기 보호 없음 | -0.6°C/초 |
| 정상화 | 그 외 기후 또는 적절한 용품 보호 | 37°C 방향으로 0.5°C/초 |
| 위험 체온 | 체온 40°C 이상 또는 10°C 이하 | HP 5/초 |

체온은 0~45°C로 제한한다. 37°C에서 무보호 폭염 15초/혹한 45초 이후 위험 구간에 진입한다. 피해는 **현재 체온** 기준이므로 장비 착용·계절 전환 후에도 안전 범위까지 회복되는 동안 계속된다. 피해는 방어력·전투 무적 시간으로 막지 않는다. 마을 실내/모닥불/음료에 의한 별도 보정은 아직 없다.

한 업데이트 도중 임계치를 넘으면 위험 구간에 머문 시간만 적분한다. 소수 HP는 누적해 정수 HP에 반영하므로 프레임마다 반올림해 피해가 없어지는 문제를 피한다. 남은 소수 피해는 안전 구간에서도 유지하고 ResetTemperature에서 비운다. 잘못된 dt/외기(NaN·무한대), 0 이하 dt, HP 0은 무시한다.

## 기존 기능과의 연결

- 방한복: 영하 기후에서 냉기 보호.
- 얼음주머니: 30°C 이상에서 낮밤 모두 열 보호.
- 우산: 30°C 이상 낮에만 열 보호. 강우는 여전히 미구현.
- 인간 주민 교감 보상인 기후 약초: 사용 후 60초 동안 냉기·열 보호. 장비와 같은 보호 입력을 사용하며 신규 규칙은 Docs/Human_Ecosystem.md를 따른다.
- 착용 여부/내구도와 기존 10초당 1 마모 정책을 재사용한다.
- Tab 인벤토리와 제작창은 시간 정지가 아니므로 체온·피해도 진행된다. ESC 휴식/기존 일시정지 중에는 멈춘다.
- 부활 및 레벨 Enter(기존 N/R 재진입 포함) 시 HP 회복과 함께 체온 37°C/누적 피해 초기화. 레벨업의 HP 완전 회복은 유지하되 체온을 자동으로 초기화하지 않는다.
- 기본 HUD와 Tab 플레이어 정보의 레벨(경험치) 바 아래에 체온 바를 표시한다. 체온 숫자는 표시하지 않는다. 바 길이는 0~45°C를 기준으로 하며 10°C 이하는 파란색, 40°C 이상은 빨간색, 그 사이 적정 범위는 노란색이다. 기존 수치 프로파일링은 유지한다.

## 계측과 확인

CPU temperature_survival_update(ms), thermal_damage_hp(프레임당 실제 감소 HP), body_temperature_millicelsius(렌더 시 체온 × 1000의 정수, 37000 = 37°C). 기존 프로파일 스키마 v1에 필드를 추가하고 기존 필드는 유지한다.

빌드·실행·테스트 실행은 하지 않았다. Tests/TemperatureTests.cpp에 폭염/혹한, 보호 회복, 임계치 통과, 분할 시간 업데이트, 사망, 잘못된 입력 사례를 추가했다. Tests/InfiniteWorldTests.cpp에 일시정지/인벤토리 창/사망·부활 연동 사례를 추가했다.

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\TemperatureTests.cpp SimpleGame\StatComponent.cpp SimpleGame\Profiler.cpp /Fe:TemperatureTests.exe
TemperatureTests.exe
```

TimeWeatherState는 데이터만 사용하므로 위 독립 테스트에는 TimeWeatherManager.cpp 링크가 필요 없다. World 연동 테스트는 Docs/Infinite_World.md의 명령에 SimpleGame\TimeWeatherManager.cpp를 포함한다.

사용자 확인: x64 Debug에서 여름·겨울의 체온 방향, 임계치 피해, 보호 용품 착용/파손, ESC 정지, Tab 창의 지속 피해, 사망 후 37°C 회복을 확인한다. 기본 달력은 120초/하루·3일/계절이며 봄 08시 시작이다. 성능 비교는 같은 x64 Release 조건에서 수행한다.
