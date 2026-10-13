# Windows C++ 로컬 게임 모니터

## 2026-10-13: 호감도·스토리 (현재 스키마 v3)

게임 재빌드/재시작 후 브라우저 새로고침과 새 토큰 연결이 필요하다. v1/v2 예시는 과거 기록이며 현재 서버/HTML은 v3를 사용한다.

- 동물 주민: ID, 이름, 종, 집 번호, 개인 호감도 /100, 선물 활동 시간, 보상 이름, 플레이어 패시브 해금 여부. 한 종의 다른 주민에게서 이미 해금했을 수 있으므로 개인 호감도 100과 종족 공유 해금을 구분한다. 집 번호는 UI에서 1부터 표시한다.
- 첫 레벨: 현재 목표, 생활 의뢰 완료 횟수, 활성 의뢰의 약초 수, 숲길 의뢰 수락 가능/진행/처치 후 보고 대기/보고 완료, 레벨 5 목표, 계절과 현재 안내.
- 튜토리얼: 환영등 의뢰 단계, 수지·돌 획득, 현재 대화 상대와 내용. 개인 호감도 시스템이 없는 모드에서는 빈 관계 표와 미제공 안내를 표시한다.
- 스토리는 실제 현재 퀘스트 상태의 요약이다. 누적 이벤트 타임라인이나 미래 시나리오를 만들어내지 않는다. 연결 중단 시 기존 패널과 함께 오래된 데이터로 흐리게 표시한다.
- `relationships`는 8열 문자열 행 배열(ID/이름/종/집/호감도/선물 시간/보상/해금), `story`는 2열 문자열 행 배열(항목/내용)이다. 각각 최대 10,000행, 셀당 UTF-8 4,096 bytes, 전체 JSON 4 MiB 제한을 유지한다. 내용은 JSON escape와 HTML textContent로 처리한다. 이는 표시용 요약 계약이며 범용 관계 저장 포맷은 아니다.
- 기존 monitor_snapshot_collect/publish 계측에 수집/직렬화 비용이 포함된다. 대사와 NPC 이름은 로컬 인증 API로만 전달하며 성능 로그에는 추가하지 않는다.
- 최대 레벨의 required_exp=0은 정상 상태로 처리한다. 이전 검증에서 이를 발행 실패로 처리하던 조건도 수정했다.

확인: G 선물 후 호감도 증가, 100 해금·같은 종 다른 주민 표시, N 유지/R 초기화, 약초 의뢰 진행/보고, 숲길 의뢰 진행/보고, 튜토리얼 전환 시 관계 표 초기화, 최대 레벨 수신을 확인한다. 빌드·실행은 수행하지 않았다.

## 2026-10-12: 위치 지도·플레이어 상태 (스키마 v2)

SimpleGame 재빌드 후 게임을 재시작하고 대시보드를 새로고침한다. 서버는 시작 시 HTML을 메모리에 읽으므로 브라우저 새로고침만으로는 실행 중 서버의 HTML이 바뀌지 않는다. 새 토큰으로 다시 연결한다.

- 플레이어 중심 XZ 위치 지도: 파란 ▲ 플레이어, 초록 ● NPC, 붉은 ◆ 적. -Z가 위, +X가 오른쪽이다. 삼각형은 위치 표식이며 실제 바라보는 방향은 나타내지 않는다.
- 슬라이더로 짧은 축의 반경을 30~400 월드 단위로 조절한다. 지도 밖 개체는 표시하지 않고 표시/전체 개수를 구분한다. 표 검색과 무관하게 수신된 전체 개체 좌표를 사용한다.
- 현재는 좌표 격자 지도다. 지형 메시·건물·통행 가능 영역을 전송하거나 게임 화면을 캡처하지 않는다.
- 플레이어 HP/최대 HP, 경험치/필요 경험치 게이지와 레벨·공격력·방어력을 표시한다. 첫 레벨의 실제 StatComponent/PlayerStats 값을 읽는다.
- 체온은 경험치 아래에 숫자 없는 바로 표시한다. 0~45 스케일, 적정 노랑·10 이하 파랑·40 이상 빨강이며 상태 문구를 함께 표시한다. 게임 체온 계산 자체는 바꾸지 않는다.
- 튜토리얼처럼 RPG 스탯이 없는 모드의 `player.stats`는 `null`이다. 위치는 표시하고 상태 게이지는 비워 이전 첫 레벨 스탯이 남지 않게 한다.
- 500ms 발행/조회, 끊김·정지 시 오래된 데이터 표시, 메인 스레드 수집과 통신 스레드 분리는 유지한다. 기존 `monitor_snapshot_collect/publish` 계측에 좌표·스탯 복사/직렬화 비용이 포함된다.

v2는 기존 v1 필드를 유지하면서 `entities[].position: {x,y,z}`와 `player: {position, stats}`를 추가한다. 좌표 단위는 게임 월드 단위이고 Y는 높이다. stats 필드는 `hp`, `max_hp`, `level`, `exp`, `required_exp`, `attack`, `defense`, `temperature_celsius`다. 좌표·체온의 NaN/Infinity는 발행 실패로 처리하며 실수는 locale 독립 JSON 숫자로 직렬화한다. 대시보드는 v2만 수락하므로 서버와 HTML을 함께 갱신한다. 아래 JSON v1 예시는 이전 계약 기록이다.

확인 항목: 이동 시 지도 추적, 음수 좌표/청크 이동, 적 처치·언로드 시 표식 제거, HP 피해/회복, 경험치·레벨업, 고온/저온 색 변경, 첫 레벨↔튜토리얼 전환, 연결 중단 시 이전 수치 흐림 표시. 빌드·실행·브라우저 결과 확인은 수행하지 않았다.

게임에 포함할 수 있는 C++14 송신 모듈과 의존성 없는 단일 HTML이다. **SimpleGame에 GameMonitor 어댑터로 연결했다.** `MonitorDemo.cpp`는 별도의 가짜 데이터 예제이며 게임 프로젝트에는 포함하지 않는다.

## SimpleGame에서 사용

1. Visual Studio에서 **x64 Debug 또는 Release로 다시 빌드**하고 SimpleGame을 실행한다.
2. 실행 콘솔의 `[monitor] Dashboard` 주소와 `[monitor] Token`을 확인한다.
3. `http://127.0.0.1:8765/`를 열고 토큰을 붙여 넣어 연결한다. 빌드 시 `dashboard.html`이 실행 파일 옆으로 자동 복사된다. 직접 파일로 열어도 된다.
4. 실제 첫 레벨/튜토리얼 주민, 생존 의뢰 몬스터, 로드된 탐험지 인간이 표시된다. 인간 사냥꾼은 몬스터로, 비선공 인간은 NPC로 집계한다.
5. 브라우저로 포커스를 옮기면 기존 게임 규칙대로 게임은 일시정지된다. 이때도 발행은 계속되며 상태는 `paused`다. 게임으로 돌아가 기존 조작으로 일시정지를 해제하면 진행 상태가 반영된다.

마을은 현재 실제 콘텐츠의 중앙 마을 1개만 내보낸다. 마을 상태는 `running/paused`이며 안전도나 기획 단계 주민 스케줄을 추측하지 않는다. 중앙 주민은 `wander` 속성에 따른 `wandering/idle`, 별도 AI 상태 필드가 없는 기존 몬스터는 `alive`, 탐험지 인간은 실제 AI 상태를 표시한다. 먼 인간의 AI는 기존 규칙대로 정지하므로 마지막 상태가 표시될 수 있다.

첫 레벨의 World ID는 `first-level/<seed>`, 튜토리얼은 `tutorial`, Channel ID는 `single-player-local`이다. 중앙 개체는 기존 Scene 이름에 `scene/<sceneRevision>/`를 붙인 런타임 ID를 사용한다. 영속 캐릭터 ID가 아니므로 새 게임/씬 재생성 사이 동일 개인 추적에 사용하지 않는다. 탐험지 인간은 기존 안정적 ID를 그대로 유지한다.

포트 점유/시작 실패는 콘솔에 알리고 게임을 계속 실행한다. HTML 파일을 읽지 못하면 파일 직접 열기용 API 서버로 재시도한다. 서버 시작 예외도 게임을 종료시키지 않도록 차단한다. 사용하지 않을 때는 실행 환경에 `SG_MONITOR=0`을 설정한다. 별도의 MonitorDemo와 SimpleGame을 같은 포트에서 동시에 실행하지 않는다.

실제 연결 소스는 `SimpleGame/GameMonitor.cpp`이며 게임 콜백은 수명과 주기 호출만 담당한다. NPC 행동·체온·월드 스트리밍 규칙은 변경하지 않았다. 이번 연결도 빌드·실행은 수행하지 않았으므로 아래 확인 절차를 직접 수행한다.

## 파일과 구조

- `MonitorServer.h/.cpp`: WinSock HTTP 서버, 스냅샷 DTO와 JSON 직렬화. Windows SDK의 `Ws2_32.lib`만 사용한다.
- `MonitorDemo.cpp`: 독립 실행 예제. 마을 2개, NPC 3명, 몬스터 1마리의 상태가 변화한다.
- `dashboard.html`: 파일로 직접 열거나 같은 C++ 서버가 `/`에서 제공한다. 외부 CDN·패키지·웹 서버 설치가 없다.

게임 소유 스레드에서 상태 복사 → `Publish()` → 최신 불변 JSON 1개 보관 → 별도 서버 스레드가 `/state` 응답 → HTML이 500ms 간격으로 조회한다. 엄밀히는 서버 푸시가 아니라 짧은 HTTP 폴링이다. 응답 완료 후 다음 요청을 예약하므로 요청이 겹치지 않으며, 표시 지연은 발행 주기와 조회 주기 및 통신 시간의 합까지 발생할 수 있다.

서버 스레드는 Actor·SceneGraph·NPC 컨테이너를 읽지 않는다. 네트워크 대기는 게임 루프 밖에서 수행하지만 DTO 복사와 JSON 조립 비용은 호출 스레드에 남는다. 매 렌더 프레임이 아니라 실제 경과 시간 기준 0.5초에 한 번 발행한다. 일시정지 중에도 현황을 발행하려면 정지된 시뮬레이션 dt 대신 애플리케이션의 실시간 타이머를 사용한다.

## 직접 빌드·확인

Visual Studio **x64 Native Tools Command Prompt**에서:

```bat
cd /d C:\2026-2GameSoftware\2026-2GSG\BaseProject_SE\Tools\Monitoring
cl /nologo /EHsc /std:c++14 /utf-8 /W4 MonitorServer.cpp MonitorDemo.cpp /Fe:MonitorDemo.exe
MonitorDemo.exe
```

1. 콘솔의 32자리 접근 토큰을 복사한다. 포트는 8765이며, 점유되어 있으면 예제와 웹 입력의 포트를 함께 변경한다.
2. `dashboard.html`을 브라우저로 직접 열고 토큰을 입력하여 연결한다. 로컬 네트워크 접근 권한 요청이 표시되면 의도한 로컬 송신기에 대한 요청인지 확인한다.
3. 파일 출처 정책으로 실패하면 **같은 실행 중인 C++ 서버**의 `http://127.0.0.1:8765/`를 연다. 서버에 HTML 경로를 주었을 때만 이 경로가 제공된다. 별도 서버 설치나 브라우저 보안 해제가 필요하지 않다.
4. 예제 콘솔에서 Q를 누르면 종료한다. 서버를 재시작하면 토큰이 바뀌므로 다시 입력한다.

주소는 `localhost` 대신 **127.0.0.1**을 사용한다. 서버는 Host 값을 엄격하게 검사하고 IPv4 loopback에만 바인딩한다. 토큰은 URL·로컬 저장소에 넣지 않으며 페이지 메모리에만 유지한다.

이번 작업에서 빌드·실행·브라우저 검증은 수행하지 않았다. 위 명령은 사용자가 실행할 확인 절차다.

## 실제 게임 연결 지점

현재 게임 프로젝트에는 `MonitorServer.cpp/.h`와 `GameMonitor.cpp/.h`를 추가했고 서버 cpp의 PCH는 껐다. 다른 프로젝트에서 재사용할 때는 송신 모듈만 추가하고 아래처럼 자체 어댑터를 연결한다. `MonitorDemo.cpp`는 별도 main이므로 추가하지 않는다. 구현 파일이 WinSock2를 먼저 포함하므로 공개 헤더를 통해 기존 Windows/OpenGL 헤더 순서를 바꾸지 않는다. 문자열 입력과 소스 인코딩은 UTF-8을 사용한다.

```cpp
// Application 소유 멤버로 유지한다. 매 프레임 생성하지 않는다.
monitoring::MonitorServer monitor;

// 초기화: 실패해도 게임은 계속 진행하고 LastError()를 개발 콘솔에 알린다.
const bool monitoringEnabled = monitor.Start(8765, "Tools/Monitoring/dashboard.html");
// Token()은 로컬 개발 콘솔에서만 확인한다. 성능 로그에는 넣지 않는다.

// 업데이트가 끝난 뒤, 0.5초 실시간 발행 주기가 되었을 때:
monitoring::Snapshot snapshot;
snapshot.worldId = "world-main";
snapshot.channelId = "single-player-local";
// 실제 마을 정의를 snapshot.villages에 복사한다.
// 실제 로드된 생존 주민/몬스터를 snapshot.entities에 복사한다.
// 다음 호출은 snapshot을 보관하지 않으므로 이후 게임 객체가 변경/해제되어도 안전하다.
if (monitoringEnabled && !monitor.Publish(snapshot))
{
    // LastError() 보고를 주기 제한한다. 잘못된 새 데이터는 기존 스냅샷을 덮어쓰지 않는다.
}

// 종료: 게임 리소스 해제 전에 명시적으로 호출하거나 소유 객체의 소멸자에 맡긴다.
monitor.Stop();
```

위 코드는 다른 프로젝트를 위한 연결 위치 설명이며 그대로 복사하면 빈 월드만 발행한다. SimpleGame에는 GameMonitor 수집 어댑터가 이미 연결되어 있다. 매핑 원칙:

| 게임 데이터 | 모니터 데이터 |
|---|---|
| 마을 동물 주민, 비선공 HumanRole::Civilian | `kind: npc` |
| 적대 몬스터, HumanRole::Hunter | `kind: monster` |
| HumanState::Wander/Chase/Return/Flee | `wandering/chasing/returning/fleeing` |
| 인간 NPC의 기존 안정적인 id | 같은 `Entity.id` 유지 |
| 주민 이름, 일정/행동 상태 | UTF-8 `name`, `state`; 현재 데이터에 없는 일정은 추측하지 않음 |
| 외부 탐험지 개체 | 빈 `villageId`; 마을 소속으로 중복 합산하지 않음 |

NPC와 몬스터는 이 대시보드에서 서로 배타적 분류다. 원본 목록에서 같은 Actor를 여러 번 넣지 않는다. 체력 0, 파괴 대기, 언로드된 개체는 제외하고 다음 발행에 반영한다. 잠자는 생존 주민은 로드된 개체라면 NPC 수에 포함한다. `state`는 생산자가 정의한 행동 상태를 그대로 표시한다.

마을 요약의 `state`는 게임 규칙에서 제공한다. UI가 개체 수만 보고 안전/위험을 임의 판단하지 않는다. 마을별 카운트는 JSON 생성기가 같은 개체 목록에서 계산한다. 목록에 없는 마을을 참조하거나 ID가 중복되면 발행에 실패한다. 비활성 청크를 모니터링 때문에 로드하거나 기존 AI/스폰/귀환 정책을 변경하지 않는다.

## JSON 계약 v1

```json
{
  "schema_version": 1,
  "world_id": "world-main",
  "channel_id": "single-player-local",
  "sequence": 1,
  "timestamp_ms": 1791414000000,
  "count_scope": "loaded_alive",
  "counts": { "npc": 1, "monster": 1 },
  "villages": [
    { "id": "village-01", "name": "솔빛 마을", "state": "평온", "npc_count": 1, "monster_count": 0 }
  ],
  "entities": [
    { "id": "resident-01", "name": "곰 주민", "state": "working", "village_id": "village-01", "kind": "npc" },
    { "id": "human-42", "name": "사냥꾼", "state": "chasing", "village_id": "", "kind": "monster" }
  ]
}
```

- 모든 ID는 문자열이며 전송상 64비트 정수 정밀도 문제를 피한다. 한 스냅샷은 한 월드·한 채널이다.
- 전역 식별 키는 `(world_id, channel_id, entity.id)`다. 향후 통합 시 이 조합으로 충돌을 방지하고 실제 월드 이동 후 대상 월드의 새 스냅샷을 발행한다.
- `sequence`는 서버 시작 시 초기화되는 발행 순번, `timestamp_ms`는 UTC Unix epoch ms다. 순번만으로 여러 프로세스의 시간 순서나 영속 세션을 추정하지 않는다. 통합 시 필요하면 `session_id`, 이동 이벤트/트랜잭션 ID를 버전 관리하여 추가한다.
- 월드 간 이동 권한·영속 저장·캐릭터 소유권 이전·멀티플레이 동기화는 이번 범위가 아니다. 전송 DTO와 게임 모델을 분리했으므로 추후 다른 통신 방식의 어댑터로 교체할 수 있다.
- 무한 월드 전체의 잠재 몬스터 수를 계산하지 않는다. 현재 발행된 로드/생존 개체 전체를 센다. 별도 영속 개체 총계가 필요하면 다른 scope/필드로 구분한다.

## 안전성·제한·성능

- 읽기 전용 GET `/state`, 선택적 GET `/`, CORS 사전 요청 OPTIONS만 제공한다. 파일 경로를 요청 URL에서 해석하지 않는다.
- 파일 페이지의 `Origin: null`과 동일 서버 origin만 허용한다. null 출처만으로 신뢰하지 않고 상태 조회에 별도 토큰을 요구한다. 일반 외부 웹사이트 출처는 거절한다. 인증 쿠키는 사용하지 않는다.
- 토큰은 재시작마다 생성되는 로컬 개발용 접근 제어다. 암호화 전송/사용자 계정 인증이 아니며 악성 로컬 프로세스에 대한 방어 수단도 아니다. 외부 NIC나 인터넷으로 공개하지 않는다.
- 요청 헤더 8 KiB, 요청 처리 총 2초, 연결은 순차 처리한다. 악성/느린 로컬 클라이언트가 대시보드 응답을 지연시킬 수 있으나 게임 스레드의 소켓 대기는 없다. 다수 관측자 지원은 후속 확장이다.
- 최신 스냅샷만 보관하며 전송 대기 큐를 쌓지 않는다. 최대 개체 10,000, 마을 1,000, 문자열 필드 1,024 UTF-8 bytes, JSON 4 MiB다. 초과 시 잘라낸 합계를 정상 값으로 내보내지 않고 Publish 실패를 알린다.
- Publish 실패 또는 중단으로 마지막 발행 후 3초가 지나면 서버가 503을 반환한다. HTML은 실패 표시와 함께 이전 표를 흐리게 표시하며 0으로 덮지 않는다. 게임 멈춤과 정상 0개 상태를 구분한다.
- JSON 따옴표·역슬래시·제어 문자는 escape하며 문자열은 유효한 UTF-8이라는 생산자 계약을 가진다. HTML은 `textContent`를 사용한다. 이름에 HTML 태그가 있어도 실행하지 않는다.
- 표는 검색 결과 최대 500행만 그리며 상단 합계는 전체 스냅샷 기준이다. 대규모 월드는 후속 페이지네이션/변경분 전송 대상으로 남긴다.
- SimpleGame에서는 `monitor_snapshot_collect`, `monitor_snapshot_publish` CPU ms와 `monitor_snapshot_entities`, `monitor_publications`, `monitor_publish_failures`를 기존 Profiler에 기록한다. 독립 예제는 Profiler에 연결하지 않는다. 작업 스레드에서 메인 스레드 전용 Profiler를 호출하지 않는다. 전송 bytes 및 네트워크 작업 시간은 현재 계측하지 않는다.
- 동일 Release·지도·해상도·이동 조건에서 모니터 비활성/발행만/브라우저 연결을 비교한다. 이번 작성만으로 성능 개선이나 실시간 동작을 검증했다고 판단하지 않는다.

## 확인 체크리스트

1. 예제에서 NPC 3 / 몬스터 1, 마을 2개, 사냥꾼 상태 변화 확인.
2. 잘못된 토큰은 403, 발행 중단은 503, 서버 종료는 연결 실패 표시 확인.
3. 빈 개체 목록은 정상 0 표시, despawn 시 다음 스냅샷에서 행과 합계가 함께 감소하는지 확인.
4. 한글·따옴표·역슬래시·줄바꿈 및 `<script>` 문자열이 텍스트로 표시되는지 확인.
5. 다른 프로세스의 포트 점유 시 시작 실패, Q 종료 직후 재시작, 반복 연결/중지 시 중복 요청 방지 확인.
6. 파일 직접 열기와 같은 서버 HTTP 열기를 각각 확인. 권한 정책 차이를 기록하고 보안을 해제하지 않는다.

## 기술 참고

- [Microsoft: WinSock select](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-select) — 제한 시간 있는 소켓 준비 상태 대기.
- [Microsoft: closesocket](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket) — Windows 소켓 해제.
- [MDN: CORS](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/CORS) — 출처 간 요청 및 사전 요청.
- [MDN: 파일 출처와 CORS](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/CORS/Errors/CORSRequestNotHttp) — 파일 출처의 브라우저별 처리 차이와 HTTP 제공 대안.
