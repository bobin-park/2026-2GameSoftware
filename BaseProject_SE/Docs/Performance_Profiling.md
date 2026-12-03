> 2026-11-21 프레임 페이싱·블룸 비용 개선: 게임 규칙은 기존 60Hz 고정 업데이트를 유지하고,
> 일반 렌더 표시는 GLFW swap interval 1로 디스플레이 주사율에 동기화한다. 프로파일러의 uncapped 모드는
> swap interval 0을 유지한다. 블룸은 1/4 해상도 ping-pong 타깃과 4패스를 사용하며 기존 Bloom GPU 범위,
> DrawCallCounter와 render_target_estimated_bytes 계측을 유지한다. 실제 개선 여부는 같은 Release·해상도·지도에서
> frame_interval_ms p95, GPU bloom/world/composite, CPU present_wait를 변경 전 로그와 비교해 판단한다.

> 환경 원본 품질 렌더링은 모델 초기화 시 구한 경계 상자를 카메라에 투영해 화면 밖 인스턴스를 제외한다.
> 기본 최대 줌아웃을 30에서 22로 줄인다. 기존 로그의 environment_lod_high는 원본 메시 제출 수,
> environment_lod_culled는 화면 밖 제외 수이며 environment_lod_low는 호환성을 위해 0으로 남긴다.
> 동일 Release·해상도·시드·경로에서 같은 줌의 제출 비용과 각 버전 최대 줌의 실제 프레임 시간을 각각 비교한다.
> frame_interval_ms p95, World GPU, sprite_world_collect, submitted_vertices를 확인한다.

> 2026-11-21 스프라이트 그림자 예산: 기존 주간 06:00~18:00 태양 그림자 조건을 유지하면서 플레이어 기준
> max(12, 1.25×view_zoom) 거리 안에서만 접지 그림자를 제출한다. 2.5 이하의 resource/·stream ... /resource/·herb/
> 채집 스프라이트는 그림자를 생략한다. 야간에는 기존처럼 전체 태양 그림자를 비활성화한다.
> sprite_shadow_instances는 실제 제출된 그림자 인스턴스 수이며 기존 sprite_world_collect와 World GPU 범위,
> 공유 quad 배치를 사용한다. 같은 Release 조건에서 접지감·경계 팝인과 World GPU·인스턴스 수를 비교한다.

> 인벤토리 7+4 UI: 2172×724 PNG 1장을 초기화 시 로드하며 기존 UI 배칭·텍스처 업로드 계측을 재사용한다. 클릭과 렌더링은 공통 슬롯 좌표를 사용한다. 새 렌더 패스나 프레임별 로드는 없으며 Release 성능 비교는 미수행이다.

> 외곽 이동 시 충돌 캐시를 무효화하는 Actor 변경을 충돌체가 있는 계층으로 제한한다. 동일 Release 설정, 시드, 이동 경로에서 collision_cache_rebuilds, cpu_collision_cache_ms, frame_interval_ms p95를 비교한다.

# 렌더링 최적화와 지속적인 프로파일링

> Scorpion 사막 몬스터: 4개 공유 자세 메시 160,512정점/10,914,816bytes, 기존 texture array의
> 1024px 선택적 레이어 1개(mipmap 포함 11,184,808bytes)를 추가한다. 기존 배칭·가시성·업로드 계측을
> 재사용하고 material layer 카운터는 실제 로드 개수(4 또는 5)를 기록한다. 청크별 GPU 캐시나
> 프레임별 메시/텍스처 생성은 없다. 실제 플레이 및 동일 조건 Release FPS 비교는 미수행이다.

> Tab 3D 초상은 플레이어 모델의 공유 메시, 재질과 현재 본 자세를 사용한다.
> 처음 열 때 256×168 RGBA8/깊이 타깃을 한 번 만들고, 열린 동안 최대 초당 15회 갱신한다.
> 닫힌 동안 초상 드로우는 없으며 타깃 메모리 약 336KiB는 종료 시 해제한다.
> GPU 시간과 드로우는 inventory_portrait 패스에, 타깃 메모리는 render_target_bytes에 기록한다.
> 실제 화면과 Release 성능 비교는 미수행이다.

> 승인 우산·얼음 주머니: 드롭 2개·착용 2개 메시 108,420정점/7,372,560bytes를 초기 공유 VBO에 추가한다.
> 제작품 아틀라스를 9칸(2304×256) v3로 교체하며 착용 시 의류 슬롯에 따라 인스턴스 1개를 추가한다.
> 기존 업로드·DrawCall·가시성 계측과 큐 상한을 유지한다. 새 패스·매 프레임 로드·청크 캐시는 없다.
> 실제 게임 실행과 동일 Release 조건의 FPS 비교는 미수행이다.

> 승인 겨울털·방한 외투: 드롭 2개와 착용 5개 메시 총 159,714정점/10,860,552bytes를 초기 공유 VBO에 추가한다.
> 기존 5칸 제작품 아틀라스를 7칸(1792×256)으로 교체한다. 외투 착용 시 기존 배치에 최대 5개 인스턴스를 추가한다.
> 기존 초기 업로드·DrawCall·InstancesVisible 계측과 전체 큐 상한을 유지한다. 새 패스·프레임별 로드·청크 캐시는 없다.
> Blender 착용 검토와 CPU 메시 로더 검사는 완료했으나 게임 실행과 동일 Release 조건 성능 비교는 미수행이다.

> 드롭 아이템: 공통 2D 셀 대신 기존 Environment3D 공유 인스턴스 배치를 사용한다.
> 밧줄/가방/방수 덮개 메시 3개를 초기화 시 읽고 나머지는 기존 메시 또는 소형 공유 임시 메시를 재사용한다.
> Actor 가시성 검사와 InstancesVisible/InstancesCulled, 기존 VBO 업로드/DrawCall 계측을 유지한다.
> 컨테이너당 최대 24개 묶음을 표시하며 기존 큐 8192개 상한을 유지한다. 새 패스·프레임별 로드·청크 GPU 캐시는 없다.
> 실제 Release FPS 비교와 게임 화면 확인은 미수행이다.

> 벌목 보상 변경: 공유 임시 통나무 메시 216정점/14,688bytes를 초기 환경 VBO에 추가한다.
> 나무당 목재 1묶음과 추가 재료 0~2묶음을 생성하되 전체 미회수 채집 드롭 256묶음 상한을 유지한다.
> seed/ID 해시는 기존 harvest/interaction CPU에, 회수는 기존 inventory 계측에 포함한다.
> 기존 환경 배치·Actor/청크 해제·DrawCall/업로드 계측을 사용하며 새 패스·프레임별 로드·GPU 캐시는 없다.
> 실제 Release 성능 비교는 미수행이다.

> 손 아이템/설치 냄비: 기존 파일의 냄비·수프·꼬치와 공유 임시 모형 4종을 초기화 시 추가한다.
> 추가 정점 59,178개/4,024,104bytes를 기존 환경 VBO에 둔다. 새 텍스처·GPU 패스는 없다.
> 선택한 손 아이템 1개와 활성 모닥불의 설치 냄비만 기존 배치/DrawCall 계측으로 표시한다.
> 왼손 ID는 초기 캐싱하고 상지 IK/손가락 보정은 animation_sample에 포함한다.
> 프레임별 로드·Actor/청크별 메시 캐시는 없으며 Release FPS 비교는 미수행이다.

> 승인 음식 4종: 바나나/미역 31,302정점/2,128,536bytes를 초기화 시 공유 환경 VBO에 추가한다.
> 수프/꼬치 메시 2개는 파일만 내보내며 현재 GPU에 로드하지 않는다.
> 1024×256 RGBA8 아이콘 아틀라스 1장(base 1,048,576bytes + mipmap)을 기존 UI 로드/계측에 포함한다.
> 기존 열매 슬롯·수중 채집 Actor와 환경 인스턴스 배치·가시성·DrawCall/업로드 계측을 재사용한다.
> 새 GPU 패스·프레임별 로드·청크별 캐시는 없다. 실제 Release 성능 비교는 미수행이다.

> 승인 제작품 5종: 건조대/식량/의류 7개 공유 메시 63,234정점/4,299,912bytes를 초기화 시 로드한다.
> 후속 사용용 소품 4개는 파일만 내보내며 현재 GPU에 로드하지 않는다. 기존 건조대 임시 메시를 대체한다.
> 1280×256 RGBA8 아이콘 아틀라스 1장(base 1,310,720bytes + mipmap)은 기존 UI 업로드 계측에 포함한다.
> 가방 1개 또는 덮개 2부분, 건조대 프레임과 활성 식량만 기존 환경 배치에 넣는다.
> 기존 environment_import/수집 CPU·environment_vertices·버퍼 업로드/DrawCall 계측을 재사용하며,
> 새 렌더 패스·프레임별 리소스 로드·청크별 캐시는 없다. Release 성능 비교는 미수행이다.

> 승인 채집물 3종: 퇴화 면·바닥판 제거 후 공유 메시 합계19,560정점/1,330,080bytes로 기존 임시 모델을 대체한다.
> 아이콘은768×256 RGBA8 아틀라스1장(+mipmap)을 기존 UI 로드/배치에 연결한다.
> 기존 환경 인스턴스 배치·버퍼 업로드/DrawCall 계측을 사용한다. 새 패스·청크별 GPU 캐시는 없으며,
> 프레임별 로딩·리소스 재생성을 추가하지 않는다. 실제 Release FPS 비교는 미수행이다.

> 나무 채집 드롭: 공유 메시 25,998정점/1,767,864bytes를 초기화 시 추가한다.
> 수지 아이콘 256² RGBA8(+mipmap)은 기존 UI 업로드 계측을 사용한다. 바닥 채집 드롭은 최대256묶음이며,
> 기존 SceneGraph/청크 해제·환경 인스턴스 배치와 UI 배칭을 재사용한다. 매 프레임 로드나 새 GPU 패스는 없다.
> Blender 투과 재질은 원본/아이콘에 유지하고 월드는 불투명 정점색이다. 실제 Release 성능 비교는 미수행이다.

> 원숭이 표정: 초기화 시1024² RGBA8 표정5장(+mipmap 27,962,020bytes)을 추가한다.
> player_model_texture_bytes와 초기 gpu_upload_bytes에 포함한다. 기존8부분 draw/World GPU 범위를 유지하며,
> 머리의 텍스처 선택과 UV 보간만 바꾼다. 상태 계산은 sprite_world_collect에 포함된다.
> Docs/Monkey_Expressions_v01.md의 게임 실행/성능 검증 경계를 따른다.

> 오른손 도구: 도끼/곡괭이 공유 정점 합계15,216개(1,034,688bytes)를 초기화 시 추가한다.
> 장착 도구 1개만 기존 환경 배치로 표시한다. 손/꼬리 잡기 보정은 animation_sample CPU에 포함한다.
> DQ는 원본 그룹 순서대로 누적한다. 새 GPU 패스·청크별 캐시·프레임별 리소스 로드는 없다.

> 2026-10-29 발/꼬리 IK: 기존 animation_sample에 표시용 보정 CPU를 포함한다. 발 2본 해석 IK,
> 꼬리 5본 CCD는 최대20회로 제한한다. 고정 크기 배열을 사용하며 새 draw/GPU 업로드는 없다.
> Docs/Monkey_Grounding_v01.md와 Docs/Monkey_Tail_IK_v01.md의 검증 한계를 따른다.

> 원숭이 런타임 v02: 행동 클립 4개는 초기화 시 추가 로드한다. 3D 횃불은 환경 공유 메시
> 12,540정점/852,720bytes와 장착 시 배치 1회를 추가하며 기존 draw/업로드/환경 계측을 사용한다.
> 실제 FPS 검증과 Blender/CPU 검증은 구분한다. Docs/Monkey_Runtime_v02.md 참고.

## 원숭이 3D 플레이어 v01 (2026-10-28)

공유 정적 메시 151,068코너/8부분, 80본 DQ 팔레트 2,560bytes를 표시 프레임마다 업로드한다.
DrawCallCounter와 기존 World GPU 범위, skeleton_import/animation_sample CPU를 재사용한다.
새 gauge player_model_vertices(정점 개수), player_model_texture_bytes(mipmap 포함 bytes)를 추가한다.
기존 animation_palettes/animation_uniform_bytes에는 환경+플레이어 비용을 합산한다.
원본 변형/CPU 검증 및 Debug 빌드와 별개로 GL 실행은 Device Guard에 차단되어 미확인이다.
FPS는 같은 Release·1920×1080·지도·이동/횃불 조건에서 이전 2D 경로와 비교해야 한다.
상세 범위·한계는 Docs/Monkey_Runtime_v01.md 참고.

그리즐리 공격 v2는 같은 2048×3072 RGBA8 시트 한 개로 교체한다(25,165,824 bytes, 동시 이중 로드 없음).
기존 sprite 수집/업로드/DrawCallCounter/World GPU 범위를 유지한다. 캔버스 quad가 넓어져
투명 영역 픽셀 작업은 늘 수 있으므로 같은 Release 조건으로 비용을 비교해야 한다.
Blender의 포즈 분리/마스크와 9본은 저작용이며 런타임 생성/새 GPU 캐시로 옮기지 않는다.
기능 및 성능 검증 경계는 Docs/Grizzly_Animation_v02.md를 따른다.

## 그리즐리 2D 컷아웃 1차 (2026-10-27)

기존 sprite 수집/World GPU/DrawCallCounter 경로로 2048×3072 RGBA8 시트 1개(25,165,824 bytes)를
초기화에만 업로드하고 sprite_atlas_bytes에 포함한다. 본/가중치/메시는 Blender 저작용이고 런타임에
스킨 메시/팔레트·새 draw/패스·청크 GPU 캐시를 만들지 않는다. 초기화 비용은 기존 셰이더 초기화 범위다.
12클립/96프레임 UV 선택은 sprite_world_collect CPU, 같은 Actor/컬링·인스턴스 카운터를 재사용한다.
추가 hit/death 표현 타이머는 기존 grizzly_boss_update에 포함하고 저장하지 않는다.
형태는 실제 Blender 렌더로 검사했지만 게임 GL/1080p·Release 성능 비교는 아직 수행하지 않았다.
Docs/Grizzly_Animation_v01.md의 동일 조건 비교와 사용자 확인을 따른다.

## 겨울 그리즐리 기능 프로토타입 (2026-10-27)

CPU grizzly_boss_update(ms)에 1개 보스의 상태·직선 이동/CanWalk·피해 요청·Actor 동기화를 포함한다.
gauge grizzly_boss_active는 마지막 업데이트의 활성 전투 수(0/1), counter grizzly_boss_impact_requests는
플레이어 범위 적중 피해 요청 수(방어/무적 적용 전)다. 스키마 v1에 필드를 추가하며 기존 의미/단위는 유지한다.
기존 공유 곰 sprite·최대 3개 ground quad·UI 배칭을 사용하며 새 GPU 리소스/패스·청크 캐시는 없다.
Actor 3개는 소유 외곽 청크와 함께 제거한다. AI BFS 요청은 추가하지 않는다.
전장 자원 배제는 기존 world_stream_generate 범위, 저장 v11은 기존 save/load 범위에 포함한다.
Device Guard가 새 테스트 실행 파일을 차단하여 GL/게임/Release 비교는 수행하지 못했다.
같은 Release/1080p/seed/계절/카메라/주변 인간 NPC·채집 상태로 frame p95, CPU boss/scene_sync/충돌,
GPU World/UI·업로드/Actor 수를 비교해야 한다. Debug 시험 진입은 FPS 검증이 아니다.
Docs/Grizzly_Boss_Prototype.md의 사용자 확인과 한계를 따른다.

## 모닥불·꼬리 횃불

공유 캠프 모델 1개(17751정점), fire-loop 1024²/torch-body 256×1024 RGBA 텍스처를 초기화에만 읽는다.
기존 sprite_atlas_bytes/draw/업로드에 포함하며 11종 환경 배치/8192 제출 상한을 유지한다.
연료는 HomeBase CPU, 광원/불꽃은 기존 World GPU/quad 배치를 사용한다.
추가 gauge fire_light_sources(0~17), tail_torch_active(0/1); 기존 필드 의미/단위는 유지한다.
거리 조명/블렌딩은 픽셀 비용을 늘릴 수 있다. 새 GPU 패스·청크 GPU 캐시·glFinish는 없다.
Docs/Campfire_Tail_Torch.md 참고. 동일 Release/1080p/seed·동선·광원 수의 성능 비교는 별도다.

## 나무 3종 공유 배치 (2026-10-26)

수종 확장 후 공유 모델 10종, imported_models=4/imported_vertices=58341,
skeleton_bones=35/skeleton_vertices=49386이다. 단위와 스키마는 유지한다.
기존 한 개 8192-byte UBO를 수종 배치 직전에 갱신하며 3종 불투명이 보이면
animation_palettes=12/animation_uniform_bytes=8960 bytes/frame이다. 같은 종의 미리보기까지
모두 제출하면 최대 24/17920이다. 이 업로드는 gpu_upload_bytes의 부분집합이며 합산하지 않는다.
텍스처 배열 2개/4층/44,739,232 bytes와 전체 인스턴스 8192개 상한은 그대로다.
개별 Actor/청크 GPU 캐시, 새 GPU 패스, 프레임별 파일/메시/텍스처 로딩은 없다.
기존 animation_sample CPU·World GPU·DrawCallCounter를 재사용한다. CPU 276건/기존 63건·별도 GL 검사는
전체 게임/1080p 60FPS 성능 증명이 아니다. 같은 Release/seed/동선/기후에서 이전 버전과 비교한다.
Docs/Blender_Tree_Species.md의 검증 범위와 사용자 확인을 따른다.

## Blender 골격 전달 2c (2026-10-26)

CPU `skeleton_import`(ms)은 초기화의 sidecar 읽기/검증/bind 역행렬 계산이다.
`animation_sample`(ms)은 보이는 나무에 대한 4위상 로컬 TRS 보간·계층/팔레트 계산·uniform 업로드를 포함한다.
스키마 v1 추가 gauge `skeleton_bones`(현재 공유 본 수 11), `skeleton_vertices`(연결된 정점 수 17931),
프레임 counter `animation_palettes`(정상 4, 나무가 안 보이면 0), `animation_uniform_bytes`(정상 2816 bytes)를 기록한다.
animation_uniform_bytes는 8,192-byte 공유 팔레트 UBO의 실제 갱신량이며 gpu_upload_bytes의 부분집합이다.
기존 gpu_upload_bytes에도 실제 UBO BufferSubData를 기록하므로 두 값을 합산하지 않는다.
공유 환경 정점 수×20 bytes 스킨 VBO는 초기화 1회 DrawCallCounter/버퍼 업로드로 기록하고 종료 시 해제한다.
기존 World GPU 범위/인스턴스 배치를 유지하며 나무당 재생 객체·Draw Call·청크별 GPU 캐시·매 프레임 파일/정점 로딩은 없다.
팔레트는 4×11본 CPU 작업이지만 정점당 4행렬 혼합·법선/접선 비용이 증가한다. FPS 개선을 주장하지 않는다.
GPU transform feedback/readback은 별도 검증 실행 파일에만 있으며 게임에 추가하지 않는다. glFinish/새 GPU 패스는 없다.
126건 CPU·기존 63건·별도 GL 검증은 실제 게임/성능 측정이 아니다. 같은 Release/1080p/seed/줌/나무 수/동선에서
CPU/GPU World·scene_sync/충돌·업로드량·프레임 p95를 비교한다. Blender_Skeletal_Pilot.md의 확인 경계를 따른다.

## Blender 환경 재질 2b (2026-10-26)

환경 GPU 정점은 40→68 bytes(파일 v2), 물은 별도 36 bytes다. 삼각형/인스턴스 배치 구조는 유지한다.
초기화 1회 `environment_material_import` CPU(ms)는 descriptor/WIC 검증·디코딩·행 반전을 포함한다.
텍스처 업로드는 기존 buffer_upload CPU 및 gpu_upload_bytes, 렌더는 기존 GPU World 범위에 기록한다.
스키마 v1에 gauge `environment_material_layers`(공유 GPU 재질 층 수 0/4),
`environment_texture_bytes`(두 배열 base+전체 mip RGBA8 상주 bytes, 드라이버 오버헤드 제외)를 추가한다.
1024²×4층×2배열의 정상 값은 4/44,739,232다. CPU base 업로드는 총 33,554,432 bytes이며
GPU 내부 mip 생성량을 CPU 업로드로 중복 계산하지 않는다. SpriteAtlasBytes/UITextureBytes에는 포함하지 않는다.
프레임별 I/O·텍스처 생성·새 GL 패스·청크 GPU 캐시는 없고 기존 공유 VBO/DrawCallCounter를 사용한다.
노멀/범프/색/roughness 샘플링 비용과 상주량이 늘므로 Draw Call 유지가 FPS 개선을 뜻하지 않는다.
별도 숨김 GL 셰이더/재질 검사는 실제 게임·Release 성능 비교가 아니다. 해당 테스트의 readback은 검증용이며
게임 렌더링/계측에는 추가하지 않았고 glFinish도 사용하지 않는다.
같은 Release·1080p·seed·줌/동선·기후에서 CPU/GPU World·scene_sync/충돌·상주량과 프레임 p95를 비교한다.
전체 게임 실행·성능 측정은 남아 있으며 Blender_Environment_Materials.md의 사용자 확인을 따른다.

## Blender 환경 메시 연결 2a (2026-10-26)

목표는 1920×1080·60FPS이며 성능 보장이 아니다. 나무 5,977/바위 2,985 삼각형의 초기 시험 예산을 사용한다.
초기화 1회 CPU `environment_mesh_import`(ms)는 파일 열기·검증·디코딩을 포함한다. 초기화가 첫 프레임 전이면 해당 프레임 로그에 남지 않을 수 있다.
스키마 v1에 gauge `environment_imported_models`(검증 성공해 공유 버퍼에 넣은 모델 수),
`environment_imported_vertices`(그 모델들의 비인덱스 정점 총수)를 추가했다. 정상 2개 파일일 때 2/26886이다.
기존 필드 의미/단위는 유지하며 gpu_upload_bytes/static_vertices/model_count와 함께 확인한다.
기존 Environment3D 공유 VBO·종별 인스턴스 배치·GPU World 범위·DrawCallCounter를 재사용한다.
호수는 별도 36-byte 정점 버퍼이며 환경만 40-byte다. 셰이더 바람 uniform만 프레임마다 바꾸고 모델 I/O/재생성은 하지 않는다.
새 GL 패스·청크별 GPU 캐시·공유 모델 복제는 없다. 정점/잎 오버드로 비용은 기본형보다 증가한다.
같은 Release/seed/1080p/카메라/생존 상태에서 frame_interval_ms p95, CPU/GPU World·scene_sync/충돌·업로드량을 비교해야 한다.
CPU/Blender 포맷 검사와 실제 게임 표시/FPS를 구별한다. 자세한 범위는 Blender_Environment_Import.md 참고.

## 생존 시작·사망 회수 (2026-10-26)

interaction/inventory_mutation은 24슬롯 이동/회수, scene_sync는 로드된 가방 Actor 생성/해제와 변환 캐시 정리를 포함한다.
전리품 이름 집합만 비교하며 정리를 위해 전체 SceneGraph를 별도로 순회하지 않는다. loot는 보존된 전체 전리품 기록 수다.
save_game/load_game와 save_bytes/load_bytes에 v8 사망 슬롯이 포함된다. 기존 단위/스키마·공유 sprite/UI 배칭을 유지한다.
새 GPU 리소스/GL 패스·청크별 캐시는 없다. 활성 Actor 수와 누적 변경 데이터 크기는 구별한다.
같은 Release/seed/해상도/가방 수·이동 경로의 성능 비교는 미실시다. 기능/정책 차단 기록은 Survival_Start_Death_Recovery.md 참고.

## 둥근 3D 물 (2026-10-24)

기본 맵 seed/물 셀 변경 시 기존 sprite 수집 범위에서 고정 해상도 윤곽 메시를 한 번 생성한다.
고정 Renderer 소유 물 버퍼/VAO 한 쌍과 1회 draw를 기존 GPU World/DrawCallCounter에 포함한다.
정점/모델 수는 static_vertices/model_count에 포함한다. 새 중첩 GPU scope나 청크별 캐시는 없다.
생성 프레임 CPU/업로드와 이후 World GPU 비용을 동일 조건으로 비교해야 한다. Rounded_3D_Lakes.md 참고.

## 환경 3D 전환 (2026-10-24)

후속 보정: 채집용/퀘스트 바위는 기존 공유 Rock 모델을 재사용한다. 지면은 기존 ground 패스에서
연속 월드 좌표의 저대비 noise를 계산하며 새 텍스처·패스·청크 캐시는 없다. 실제 GPU 비용 비교 전이다.

기존 world 수집/WorldSubmit CPU와 GPU World 범위에 공유 메시 인스턴스 배치를 포함한다. 중첩 GPU scope는 없다.
실제 draw/upload는 DrawCallCounter, 공유 정점/모델은 static_vertices/model_count, 가시성은 기존 인스턴스 카운터로 기록한다.
8종 모델/전체 제출 8192개 상한이며 청크 GPU 캐시·프레임별 메시 재생성은 없다. 새 스키마나 기존 단위 변경은 없다.
삼각형/가림/라이팅 비용이 늘어 성능 개선을 주장하지 않는다. 동일 Release/seed/카메라/Actor 조건으로 CPU·GPU·충돌·동기화 로그를 비교해야 한다.
빌드 성공만 확인했고 실제 GL 실행/Release 비교는 전이다. Hybrid_3D_World.md 참고.

## 제철 텃밭 (2026-10-24)

기존 interaction/inventory_mutation/UI 배칭에 상수 크기 계절별 수량 계산과 안내를 추가했다.
작물별 프레임 갱신/새 GL 패스/텍스처/외부 청크 상태는 없다. 예고판 문자열은 기존 text 실측으로 폭을 맞춘다.
실행·Release 비교 전이며 Seasonal_Gardening.md의 사용자 확인을 따른다.

## 계절 예고 (2026-10-24)

기존 UI 수집/배칭·DrawCallCounter 안에 고정 크기 날짜 조회/양피지 nine-slice/3줄 글자를 추가한다.
새 GL 패스·텍스처·매 프레임 로딩은 없다. 예고 조회는 달력 상태나 업데이트 횟수를 바꾸지 않는다.
동일 Release 조건 비교 전이며 사용자 확인은 Weather_Forecast.md를 따른다.

## 음식 보존·식사 효과 (2026-10-24)

기존 inventory_mutation/interaction에 입출고 시 기간 배율 환산과 식사 정수 계산을 추가했다.
기존 보관 배칭을 재사용하며 프레임별 슬롯 만료 갱신/새 패스/새 로딩은 없다.
저장 필드 수는 v6과 동일하다. 같은 음식/시설 수의 Release 비교 전이며 Food_Preservation.md를 따른다.

## 신선도 표시 (2026-10-24)

inventory_mutation 내 슬롯 복사 크기와 음식 Remove의 최대 24칸 정렬이 추가된다.
신선도는 만료 시각 조회이며 프레임별 슬롯 누적 갱신은 없다. 기존 UI quad/DrawCallCounter를 재사용한다.
저장 슬롯당 double 2개가 늘어난다. 같은 가방/보관 수량으로 Release 로그를 비교한다. 실행 비교 전이다.

## 작은 텃밭 (2026-10-24)

최대 두 밭은 기존 home_base/interaction/inventory_mutation 및 sprite 수집·컬링 계측을 재사용한다.
기존 ground 셰이더/공유 나무 아틀라스/UI quad만 사용하며 새 패스·GPU 캐시·로딩은 없다.
작물별 매 프레임 성장 갱신 없이 완료 시각을 비교한다. 범위와 Release 확인은 Gardening.md 참고.

## 마을 거점 (2026-10-23)

home_base CPU(ms)는 설치 위치/거리/통로 BFS 검증을 기록한다. 입출고는 inventory_mutation을 재사용한다.
시설은 최대 16개, 공유 2칸 아틀라스는 초기화 1회 업로드하며 sprite_atlas_bytes/gpu_upload_bytes에 포함한다.
월드와 UI 아이콘은 같은 GL 텍스처를 참조하고 UI 메모리 카운터에는 중복 계산하지 않는다.
기존 인스턴스 버퍼/정렬/DrawCallCounter/UI 배칭을 유지한다. 시설별 GPU 캐시나 새 패스는 없다.
씬 충돌 캐시 무효화는 기존 SetCollider/SetWorldPosition/SetActive API를 사용한다.
저장 v2에 보관 슬롯/시설이 추가되므로 파일 bytes와 저장 지연이 증가할 수 있다.
빌드·실행·Release 비교는 수행하지 않았다. 같은 seed·시설 수·미리보기/보관 UI 조건으로 비교한다.

## 최소 저장 (2026-10-23)

스키마 v1에 save_game/load_game CPU 포함 시간(ms), save_bytes/load_bytes(성공 파일 크기 bytes)를 추가했다.
파일 경로·사용자 입력·저장 내용을 성능 로그에 기록하지 않는다. 수동 작업에만 실행하고 매 프레임 I/O는 없다.
디코딩은 임시 월드와 원본 월드를 함께 보유하므로 메모리/일시정지 지연을 비교해야 한다.
검증용 청크 생성은 world_stream_generate CPU에 포함하지만 stream_chunks_loaded에는 넣지 않는다.
불러오기 최종 Scene 재구성은 기존 scene_sync/world_stream_update 범위다. 새 GL 패스/청크 GPU 캐시는 없다.
수동 저장은 휴식 중이므로 분석 시 -IncludePaused를 사용한다. 실행/Release 비교는 하지 않았다.
사용·복구·테스트 링크 규칙은 Docs/Save_Game.md를 따른다.

## 제작 상태 조회 (2026-10-23)

CraftAvailability는 고정 길이 재료/부족 목록을 반환하며 제작 트랜잭션은 기존
CpuMetric::Crafting 및 시도/성공 카운터를 재사용한다. UI 상태 조회는 기존 HUD CPU 범위에서
현재 8개 제작법과 24슬롯 인벤토리를 검사한다. 신규 렌더 패스·GPU 리소스·매 프레임 로딩은 없다.
상태 표시로 UI quad/문자 수와 CPU 조회량은 증가한다. 성능 개선을 주장하지 않으며
실행·Release 비교는 수행하지 않았다. 레시피 확장 시 동일 조건 로그로 비용을 확인한다.

## 포만감 생존 (2026-10-23)

추가 CPU scope `survival`(ms), counter `hunger_damage`(구간 HP 피해), gauge `fullness_milli`
(현재 포만감×1000, 0~100000)을 기록한다. 기존 schema_version 1의 필드 추가이며 기존 필드 의미는 유지한다.
UI/제작은 기존 배칭과 계측을 재사용하며 별도 리소스 로딩/패스가 없다. Release 비교는 하지 않았다.

## 강 내부/외곽 (2026-10-18)

공유 물/강둑 texture 두 장을 초기화 때만 업로드하고 Renderer 종료 시 해제한다.
sprite_atlas_bytes 및 gpu_upload_bytes에 포함한다. 기존 sprite_world_collect/GPU ground,
SpriteGround/DrawCallCounter를 재사용하며 추가 GL draw/패스/청크 GPU 캐시는 없다.
컬링된 물 셀 경계에 최대 4개 ground 인스턴스를 추가한다. 자원/충돌/생성 데이터는 변경하지 않는다.
실행·Release 성능 비교는 하지 않았다.

## 소형 제작 UI (2026-10-18)

crafting-ui-v1은 초기화 1회 로딩/업로드하고 Renderer 종료 시 해제한다.
기존 UITextureBytes/gpu_upload_bytes/UI queue/DrawCallCounter를 사용하며 새 패스는 없다.
기존 Crafting CpuScope/시도·성공 카운터는 CraftingSystem::Craft 경로를 유지한다.
제작창 중 월드 업데이트 비용은 계속 발생한다. 실행·Release 성능 비교는 하지 않았다.

## 대화 UI 패널 (2026-10-16)

2026-10-17: 본문은 9-slice 9 quad, 이름표는 같은 텍스처의 1 quad로 표시한다.
모두 기존 UI queue와 draw 계측을 사용하며 새 패스/매 프레임 업로드는 추가하지 않는다.
quad 수는 늘어나므로 Draw Call/FPS 개선을 주장하지 않는다. 실행 비교는 하지 않았다.

직사각형 dialogue PNG는 기존 ui::LoadTexture로 초기화 때 한 번 업로드하고 Renderer가 해제한다.
UITextureBytes/gpu_upload_bytes와 기존 UI queue/DrawCallCounter를 재사용한다.
기존 대화 카드 대신 텍스처 quad를 사용하며 별도 렌더 패스나 매 프레임 로딩은 추가하지 않는다.
빌드·실행·성능 비교는 하지 않았다.

## 원숭이 idle 시트 (2026-10-15)

공유 캐릭터 texture array를 8→9층, 프레임 UV/크기 uniform을 64→72개로 늘렸다.
body-motion.png의 상/하단을 걷기/idle 층으로 분리해 초기화 때만 업로드하고 Renderer 종료 시 해제한다.
sprite_atlas_bytes와 gpu_upload_bytes는 실제 배열 용량/업로드를 기록한다.
정지 호흡은 기존 sprite_world_collect와 GPU world에서 프레임만 선택하며
인스턴스 크기/Draw Call/Actor/채집 판정은 추가하지 않는다. 성능 비교는 동일 Release 조건에서 한다.
빌드·실행·성능 측정은 하지 않았다.

## 지형 리소스 연결 (2026-10-15)

Biomes PNG 6장을 공유 6층 texture array(각 1254x1254 RGBA8)에 초기화 때만 업로드한다.
37,740,384 bytes를 sprite_atlas_bytes에 포함하고 실제 업로드는 gpu_upload_bytes에 기록한다.
해당 GPU 배열은 Renderer 종료 시 해제하며 청크별 GPU 캐시는 만들지 않는다.
기존 ground/sprites Draw Call과 sprite_world_collect/GPU world/인스턴스 계측을 유지한다.
시각 장식은 청크당 최대 4개이며 기존 청크 Actor에 종속되고 충돌/AI/채집 상태는 바꾸지 않는다.
GL_LINEAR 샘플링이며 지형 경계 마스크/무봉제 타일 경계 보정은 후속 과제다.
빌드/실행/성능 측정은 하지 않았다.

## 꼬리 곡선·확대 보정 (2026-10-15)

꼬리 구간은 20→40개로 세분화하고 끝 부품의 중심 앵커를 보정했다.
tail_segments 최대값은 40으로 변경되며 끝 부품은 여전히 제외한다.
기존 sprite_world_collect/sprite_world_instances/GPU world/업로드 계측을 공유한다.
새 리소스/Draw Call/패스는 없으며 꼬리 인스턴스는 최대 21→41개다.
휠 최소 직교 범위는 16→8이며 최대 축소 범위 30과 기본 23은 유지한다.
확대 조건에 따라 화면 내 인스턴스 수가 달라지므로 동일 zoom/해상도/Release에서 비교한다.
빌드/실행/측정은 하지 않았다.

## 인벤토리 자원 아이콘 (2026-10-15)

바나나·돌은 기존 소형 미니맵 텍스처를 재사용하고 목재 PNG만 한 번 추가 로드한다.
목재 base/mip 상주량은 ui_texture_bytes, base 업로드는 gpu_upload_bytes로 기록한다.
하단/Tab/제작 UI는 기존 ui_collect/ui_submit/GPU ui와 순서 보존 배칭을 유지한다.
아이템별 텍스처 전환으로 ui_batches가 증가할 수 있으며 성능 향상을 주장하지 않는다.
빌드/실행/측정은 수행하지 않았다.

## 미니맵 소형 표식·축소 필터 (2026-10-15)

markers-small-v4.png를 초기화 시 알파 가중 면적 평균으로 32x32 아이콘 8개에 축소한다.
16px 패딩을 포함한 256x128 RGBA atlas로 업로드하며 큰 원본 CPU 픽셀은 로딩 종료 때 해제한다.
프레임/표식만 GL_LINEAR_MIPMAP_LINEAR, 최대 level 4를 사용하고 초기화 때 한 번 밉맵을 생성한다.
ui_texture_bytes는 실제 base 및 mip 1~4의 RGBA 상주 bytes 합계다. gpu_upload_bytes는 CPU에서
업로드한 base 픽셀 bytes만 기록하며 GPU 내부 밉맵 생성량을 CPU 업로드로 세지 않는다.
초기화 비용은 기존 shader_compile_link, 렌더는 기존 ui_collect/ui_submit/GPU ui로 계측한다.
기존 글자/인벤토리/계절 PNG 샘플링·표시 밀도·Draw Call 경로는 유지한다.
Tests/MinimapLayoutTests.cpp에 UV/패딩/면적 평균/완전 투명 회귀 소스를 추가했다.
빌드·실행·성능 측정은 수행하지 않았다. 같은 Release 조건으로 비교해야 한다.

## 손그림 미니맵 적용 (2026-10-15)

프레임/표식 PNG 두 장을 초기화 때 한 번 디코딩/업로드하고 Renderer 종료 시 해제한다.
추가 상주 RGBA 용량은 1254x1254x4x2 = 12,580,128 bytes이며 ui_texture_bytes에 포함한다.
기존 ui_collect/ui_submit/GPU ui/ui_quads/ui_batches/gpu_upload_bytes 계측을 공유한다.
지형은 최대 26x26 후보 셀을 유지하며 표식의 화면 좌표와 UV를 CPU 클리핑한다.
자원/주민/적은 기존 활성 컨테이너에서 순회하고 새 Actor/GL 패스/매 프레임 로딩은 없다.
PNG 텍스처 전환으로 UI 배치 수가 바뀔 수 있다. FPS 향상을 주장하지 않으며
같은 Release·해상도·seed·동선 조건에서 실제 전후 로그 비교가 필요하다.
빌드/실행/성능 측정은 수행하지 않았다.

## 열매별 단발 수확 (2026-10-15)

열매 수/남은 슬롯 비트는 자원 객체에 고정 unsigned 2개를 추가하며 변경된 청크 상태에 함께 저장한다.
나무마다 최대 2개 열매를 기존 공유 atlas/인스턴스로 제출한다. 새 draw/pass/텍스처는 없다.
기존 sprite_world_collect/sprite_world_instances, interaction/harvest, inventory_mutation,
stream_resource_overrides 계측을 유지한다. harvest_rewards는 여전히 보상 성공 횟수이며
이후 과일 1회 보상 수량은 1개이므로 과거 로그의 아이템 총량으로 해석하지 않는다.
빌드/실행/성능 비교는 수행하지 않았다.

## 과일 채집 후 나무 유지 (2026-10-15)

바나나/코코넛 고갈은 열매 quad만 제외하며 나무 인스턴스·청크 충돌은 유지한다.
기존 sprite_world_collect/sprite_world_instances/world_stream_update/충돌 계측을 재사용한다.
고갈 나무는 자원마다 1개의 기존 공유 인스턴스이며 새 텍스처/draw/pass는 추가하지 않는다.
청크 해제·변경 상태 저장 규칙은 유지한다. 테스트 소스만 갱신했고 빌드/실행은 하지 않았다.

## 분리 꼬리 적용 (2026-10-15)

스키마 v1 추가 필드 tail_segments는 화면 내 꼬리 중간/연결 구간 제출 수(최대 20, 끝 부품 제외),
tail_gather_active는 화면 내 플레이어의 꼬리 채집 상태(0/1)다. 숨김/화면 밖이면 0이다.
곡선 수집/배치는 기존 sprite_world_collect, Actor 접촉 갱신은 scene_sync,
채집 갱신은 neck_action/interaction/harvest, GPU 샘플링은 GPU world에 포함한다.
tail-parts 초기 RGBA bytes는 sprite_atlas_bytes, 실제 업로드는 gpu_upload_bytes에 포함한다.
보행 texture array는 여전히 8층이며 원숭이 층만 body-walk.png로 교체한다.
꼬리 최대 21 인스턴스를 기존 sprites draw에 넣고 추가 draw/pass/GL 동기화는 하지 않는다.
shader_compile_link에 초기 부품 경계 분석 비용이 포함된다. 실행 성능 비교는 하지 않았다.

## 원숭이 플레이어 전환 (2026-10-15)

보행 배열은 7→8층(원숭이 추가). sprite_atlas_bytes/gpu_upload_bytes에 실제 배열 용량을 기록한다.
원숭이 초상화의 별도 2D 텍스처는 ui_texture_bytes에 포함한다. 기존 glyph 데이터와 분리한다.
선택 도구는 기존 월드 인스턴스 2개이며 새 draw/pass는 없다. CPU sprite_world_collect,
GPU world, ui_collect/ui_submit 및 업로드/메모리 카운터를 동일 Release 조건으로 비교한다.
giraffe_movement/neck_action/neck_trigger_events/neck_target_hits 이름은 로그 호환을 위해 유지하나
이제 원숭이 이동/손·도구 접촉을 의미한다. 과거 종족과 동작 차이는 이 전환 이력으로 구분한다.
FPS 개선을 주장하지 않으며 실행 성능 측정은 하지 않았다.

## 손그림 HUD 연결 (2026-10-15)

계절/날씨/시간 패널과 인벤토리 프레임은 초기화 시 두 PNG를 한 번 WIC 디코딩/업로드한다.
초기화 비용은 shader_compile_link, 실제 업로드는 gpu_upload_bytes에 포함한다.
스키마 v1 추가 필드 ui_texture_bytes는 HUD PNG 두 장의 상주 RGBA bytes(글자/월드 제외),
ui_triangles는 프레임에 제출된 계절 바늘 삼각형 수다. ui_quads에는 삼각형을 넣지 않는다.
렌더 비용은 기존 ui_collect/ui_submit/GPU ui/ui_batches에서 확인한다. 별도 GPU 패스나
즉시 모드 draw를 추가하지 않았다. 배경을 먼저 제출해 슬롯별 텍스처 교체를 피한다.
새 UI가 FPS를 개선했다는 의미는 아니며 동일 Release 조건의 전후 로그 비교가 필요하다.
빌드/실행/성능 측정은 수행하지 않았다.

## 캐릭터별 보행 확인

스키마 v1 추가 카운터 sprite_bear_walkers / sprite_fox_walkers / sprite_hunter_walkers는
프레임에서 보행 시트를 선택한 화면 내 캐릭터 수다. sprite_npc_walk_frame_changes는
NPC가 이전 렌더와 다른 보행 프레임/방향을 선택한 횟수다. 정지/화면 밖 캐릭터는 포함하지 않는다.
이 값이 양수여도 최종 화면을 검증한 것은 아니며 시트 재생 선택을 확인하는 지표다.
기존 sprite_world_collect/업로드/GPU world 경로를 재사용하고 Draw Call은 추가하지 않는다.
실행 측정은 하지 않았다.

## 3D 경로 폐기

ModelCache/InstanceQueue/ChunkQueue 및 구형 shadow map/입자/3D 셰이더를 제거했다.
현재는 SpriteWorldRenderer의 공유 리소스/texture array/인스턴스와 UI 배칭을 사용한다.
미사용 2048 shadow map 추정 용량도 render_target_estimated_bytes에서 제외했다.
기존 로그 호환을 위해 과거 enum/필드명은 유지하며, 현재 해당 경로의 0은 의도된 미실행이다.
삭제 목록과 사용자 확인은 Docs/Legacy_3D_Removal.md를 따른다. 실행 측정은 하지 않았다.

## 2D 월드 전환 (2026-10-14)

NPC 최소 보행 cadence 보완은 기존 화면 내 보행 캐시에 시간값 float 하나를 추가한다.
인스턴스 레코드/텍스처/Draw Call은 늘리지 않는다. 계산은 sprite_world_collect에 포함하며
시뮬레이션 시간 차이만 사용한다. AI 이동량·갱신 빈도는 변경하지 않는다. 실행 측정은 하지 않았다.

최신 보행은 7종 PNG를 공유 texture array로 로딩해 프레임 선택으로 재생한다.
이전 UV 변형은 제거했다. 인스턴스 76 bytes/월드 최대 3 draw는 유지한다.
시트 알파 분석/texture array 업로드는 초기화 시 한 번이며 shader_compile_link의 초기화
포함 시간에 들어간다(정상 프레임과 비교하지 않는다). sprite_atlas_bytes는 기본 아틀라스+
보행 배열의 RGBA bytes, gpu_upload_bytes는 실제 패딩 업로드까지 기록한다. 캐시/프레임
선택은 sprite_world_collect, 샘플링은 GPU world로 비교한다. 빌드/실행 측정은 하지 않았다.

이전 이력(현재 대체됨): 화면 내 캐릭터의 이동 거리 기반 위상 캐시와 다리 UV 변형을 사용했다.
GPU 속성 두 float 추가로 인스턴스 레코드는 76 bytes다. Draw Call/텍스처 업로드는 추가하지
않는다. 캐시 수집·정리 비용은 sprite_world_collect, 버퍼 bytes는 gpu_upload_bytes,
셰이더 변형은 GPU world에 포함한다. 같은 이동/정지 조건으로 비교하며 아직 측정하지 않았다.

겹침 수정에서는 지면 변환 시 단위 법선 대신 크기를 보존하는 벡터 변환을 사용한다.
접지 그림자/스프라이트는 지면 깊이와 분리한 painter 합성으로 처리한다. 발 위치 정렬 키
float 추가로 레코드는 64→68 bytes이며 Draw Call 수는 늘리지 않는다. 기존
sprite_world_collect/gpu_upload_bytes/GPU world로 비교한다. 빌드·실행 측정은 하지 않았다.

기본 월드 패스는 공유 quad/아틀라스 인스턴싱을 사용한다. 지면·접지 그림자·스프라이트
최대 3회 제출이며 후처리/UI는 별도다. CPU sprite_world_collect(ms),
sprite_world_instances, sprite_ground_instances, sprite_atlas_bytes를 스키마 v1에 추가한다.
기존 필드의 단위는 유지한다. GPU world에 접지 그림자/물결/불빛을 포함하며 3D GPU shadow
패스는 기본 경로에서 실행하지 않는다. sun_shadows_enabled는 현재 접지 그림자 활성 여부다.
세부 비교·사용자 확인 범위는 Docs/Sprite_World_Rendering.md를 따른다. 성능 측정은 하지 않았다.

## 박박사 튜토리얼 계측

CPU starting_tutorial_flow(ms)는 안내 확인 및 조건 달성 전환 처리 시간을 기록한다. starting_tutorial_transitions는 프레임의 단계 변경 횟수이며 설명 다시 열기는 제외한다. 기존 스키마 v1 필드 의미는 유지한다. 채집/제작/관계/기후/인간은 기존 해당 구간을 재사용한다. 교습 자원과 안내 패널은 공유 모델·UI 배칭을 사용하고 전용 GPU 패스는 추가하지 않는다. 빌드·실행·성능 비교는 수행하지 않았다.

## 모니터링 관리 요약 문서

Game_Summary.md는 모니터 서버 시작 때 한 번 읽고 대시보드 연결 때 인증 /summary로 요청한다. 500ms 상태 수집에 포함하지 않으며 게임 스레드의 새 프레임별 작업/GL 호출은 없다. 서버 작업 스레드에서 기존 Profiler를 호출하지 않는다. 문서 파일 로드/네트워크 전송은 현재 별도 계측하지 않는다. 기존 monitor_snapshot_collect/publish의 의미는 유지한다.

## 동물 선물 (2026-10-13)

AnimalNPC 선물 확인·거래는 기존 interaction CpuScope, 수량 차감은 inventory_mutation에 포함한다. 새 로그 필드나 GL 패스는 없다. 부엉이 야간 관측 범위 확대는 기존 컬링·인스턴싱을 사용하며 visible_instance_submissions 및 CPU/GPU 제출 시간을 같은 Release·시간대 조건에서 비교한다. 빌드/실행 측정은 하지 않았다.

## 로컬 대시보드 계측 (2026-10-08)

SimpleGame의 GameMonitor가 500ms 실시간 간격으로 현재 상태를 읽고 기존 WinSock 송신 모듈에 발행한다. 시뮬레이션 일시정지와 별개로 발행하며 게임 객체는 메인 스레드에서만 읽는다. 렌더링이나 AI 동작을 추가하지 않는다. 사용법은 `Tools/Monitoring/README.md`를 따른다.

기존 스키마 v1에 다음 필드를 추가하며 기존 필드 의미는 유지한다.

- CPU `monitor_snapshot_collect` (ms): 현재 개체/마을 상태를 DTO로 복사하는 시간.
- CPU `monitor_snapshot_publish` (ms): 유효성 검사, JSON 직렬화 및 최신 스냅샷 교체 시간. 네트워크 전송 시간은 포함하지 않는다.
- `monitor_snapshot_entities`: 발행 시도 프레임의 수집 개체 수. 발행 없는 프레임은 0이며 상주 총계로 해석하지 않는다.
- `monitor_publications`: 프레임의 성공 발행 횟수.
- `monitor_publish_failures`: 프레임의 수집/발행 실패 횟수. 시작 실패는 콘솔에서 확인한다.

CpuScope 및 Profiler::Set/Add는 메인 스레드에서만 사용한다. 토큰·NPC 이름·대사는 성능 로그에 기록하지 않는다. 소켓 작업 스레드의 CPU/송신 bytes는 이번 범위에서 계측하지 않는다. 같은 Release·seed·해상도·이동 조건에서 `SG_MONITOR=0`, 서버만 실행, 대시보드 연결 조건을 비교한다. 브라우저 전환 시 기존 포커스 일시정지가 발생하므로 실행 중 비교는 게임 포커스를 유지한 조건으로 맞춘다. 빌드·실행·성능 측정은 수행하지 않았다.

## 인간 NPC 계측

CPU human_npc_update(ms), 프레임당 human_npc_route_requests/attacks/rewards, 상태값 human_npc_active/simulated/changed_records를 스키마 v1에 추가한다. 기존 필드 의미는 유지한다. 외부 청크당 최대 1명, 가까운 48단위에서만 AI 처리, 경로 요청은 고정 업데이트당 최대 2건이다. 공유 인간 모델의 인스턴싱·컬링·GPU 캐시, SceneGraph 충돌 스냅샷 비용도 같이 비교한다. 세부 정책은 Docs/Human_Ecosystem.md를 따른다.

## 체온 계측

`temperature_survival_update` CPU ms, `thermal_damage_hp` 프레임당 실제 감소 HP, `body_temperature_millicelsius` 렌더 시 체온 × 1000 정수(37000 = 37°C)를 추가한다. 기존 스키마 v1 필드 의미는 유지한다. 세부 정책은 Docs/Temperature_Survival.md를 따른다.

## 제작 계측

슬롯 인벤토리의 `inventory_mutation`(CPU ms)은 Add/Remove/DamageSlot 및 제작 가능 여부를 위한 복사본 검사 비용을 포함한다. `item_durability_lost`는 프레임당 감소한 내구도 포인트 합계, `item_broken`은 파손 개수다. 기존 스키마 v1 필드에 추가하며 기존 의미·단위는 유지한다. 제작 CPU는 내부 inventory_mutation 시간을 포함하므로 합산하지 않는다. Tab 창의 단순 기린 이미지와 내구도 바는 UI 배칭을 공유한다.

스키마 v1의 추가 CPU `crafting_transaction`(ms)는 레시피 검사와 Inventory 거래를 포함한다. `craft_attempts`, `craft_successes`, `harvest_tool_blocked`는 프레임당 시도·성공·도구 부족 타격 건수다. 기존 필드의 단위는 바꾸지 않는다. 하단 인벤토리/제작 아이콘은 기존 UI 배칭과 ui_collect/ui_submit/ui_quads/ui_batches/gpu_upload_bytes를 공유한다. 같은 Release 환경에서 창을 닫은 상태와 연 상태의 로그로 비용을 비교한다.

## 무한 월드 스트리밍 계측

CPU `world_stream_update`는 생성·해제·Actor 동기화를 포함하고 `world_stream_generate`는 후보 청크 데이터 생성만 측정한다(ms, 중복 합산 금지). `stream_chunks_loaded/unloaded`는 프레임당 작업량, `stream_active_chunks`와 `stream_resource_overrides`는 현재 활성 청크와 변경 자원 기록 개수다. 활성 청크 상한은 49이며 생성은 고정 업데이트당 2개까지다(한 렌더 프레임에 여러 고정 업데이트가 있을 수 있다). 변경 기록 수는 실제 수정 자원 수에 비례하므로 활성 청크 수와 분리해서 확인한다. 기존 인스턴스·컬링·업로드·Draw Call 지표도 같은 조건에서 비교한다. 세부 구조는 `Docs/Infinite_World.md`를 따른다.

## 목 채집·성장·태양 그림자 계측

스키마 v1에 CPU `stat_progression`, `harvest_resolve`, `day_night_shadow_update`(ms), 카운터 `player_level_ups`, `harvest_neck_hits`, `harvest_rewards`, `sun_shadows_enabled`(0/1)를 추가한다. 자원 피해/보상은 기존 interaction에 포함되므로 CPU 시간을 합산하지 않는다. 18:00~06:00에는 shadow GPU 패스와 Draw Call을 생략한다. 야간 GPU coverage 감소는 의도된 생략일 수 있으므로 sun_shadows_enabled와 함께 해석한다. 상세 구조와 사용자 확인은 `Docs/Harvest_Progression_Shadows.md`를 따른다.

## 프레임워크 계측 추가 (2026-09-27)

스키마 v1의 추가 CPU 필드는 `time_weather_update`, `world_connectivity_repair`(ms)다. `world_generate`는 새 WorldManager의 후보 생성·검증 전체를 포함하므로 복구 구간과 합산하지 않는다. 카운터 `world_generation_attempts`는 후보 시도 수, `world_generation_bfs_nodes`는 방문 노드 처리 횟수(반복 검증 포함), `world_generation_carved_cells`는 연결 복구로 변경한 타일 수다. 기본 시작 시 생성은 첫 렌더 프레임 이전이므로 프레임 로그에 남지 않을 수 있다. 메뉴 N/R 재생성을 통해 생성 비용을 수집한다. 일반 FPS 비교에서는 재생성 프레임을 별도로 구분한다.

상태 API·시간 설정·생성 알고리즘과 테스트는 `Docs/Game_Framework.md`를 따른다. 낮밤은 캐시된 uniform 위치로 밝기만 전달하고, 타일 레이어 지면은 기존 정적 청크에 포함한다. 새로운 프레임별 모델 생성이나 즉시 모드 Draw Call은 추가하지 않는다.

## 적용 구조

- UI: Actor 변환을 CPU에서 수집하고, **연속한 동일 텍스처 명령만** 합친다. 반투명 패널/문자의 출력 순서를 보존한다. 패널의 흰 픽셀도 글자 아틀라스를 사용한다.
- 미니맵: 고정 Grid 경로는 하나의 화면 공간 Actor와 캐시 메시를 사용한다. 첫 레벨의 플레이어 추적 지도는 연속 이동·경계 잘라내기를 위해 한 지형 Actor 안에서 최대 26×26셀의 UI 사각형을 매 프레임 제출한다. 탐험 거리와 무관하게 지형 작업량을 제한하고 기존 UI 배칭/업로드를 공유하며 셀별 Actor나 즉시 모드 Draw Call을 만들지 않는다. `ui_submit` 및 기존 UI 사각형·배치·업로드 지표로 이동/정지 비용을 비교한다.
- 한글: 문자열별 텍스처 대신 글자·크기별 GDI 래스터 결과를 1024×1024 아틀라스에 보관한다. 최대 8장/32 MiB, 8192글자 항목이며 용량 초과 시 '?'로 대체하고 카운터를 올린다. UTF-16 BMP 한글 중심의 프로토타입이다.
- SceneGraph: Actor의 로컬 버전과 부모 월드 버전으로 캐시를 갱신한다. NPC 하나의 이동이 무관한 정적 Actor 전체를 무효화하지 않는다. 부모 변경은 자식 조회 시 전파된다.
- 동적 모델: 주민·플레이어·인간·전리품 등 캐시 모델을 GPU에 한 번 업로드하고 모델별 인스턴스 행렬/법선/애니메이션/피격 색상만 전송한다. 걷기 변형은 셰이더로 이전했다. 작은 절차식 표식/체력바/일부 이펙트는 기존 경로를 유지한다.
- 정적 배경: 32단위 청크의 공유 VBO와 범위를 캐시한다. 큰 지면/길 삼각형은 전역 배치다. 보이는 범위만 **glMultiDrawArrays 한 호출**로 제출한다. Actor 변환/표시 변경 시 정적 메시를 다시 반영한다.
- 컬링: 인스턴스와 배경 청크의 AABB를 카메라/광원 프러스텀에 각각 검사한다. 애니메이션 여유를 둔다. 반투명 입자는 기존 뒤→앞 정렬을 유지한다.

UI의 수백 호출을 제거하는 것이 주된 Draw Call 감소다. 인스턴싱은 기존 세계 전체의 단일 동적 버퍼보다 모델별 호출 수가 늘 수 있지만, CPU 정점 복사·변형·업로드를 줄인다. MultiDraw의 API 호출 수 감소는 GPU 내부 작업이 모두 한 번이 된다는 뜻이 아니다. 실제 FPS 개선은 실행 측정 전에는 보장하지 않는다.

## 실행 및 저장 위치

게임을 실행하면 기본적으로 계측한다. 콘솔은 약 1초마다 실제 FPS, 프레임 간격 p95, 평균 Draw Call을 출력한다. 이전의 [Frame 130]은 FPS가 아니라 프레임 번호였다.

상세 로그: **실행 파일 옆 Logs/profile-시각-PID-0.jsonl ~ -3.jsonl**.

- 렌더 스레드는 구조화된 수치만 최대 512개 큐에 넣고, 별도 스레드가 JSON 직렬화·파일 기록·콘솔 요약을 수행한다.
- 큐 경합/용량 초과 시 렌더 스레드를 기다리게 하지 않고 기록을 버린다. 손실 누계가 로그/콘솔에 표시된다.
- 파일 하나당 약 8 MiB, 실행 세션당 4개를 순환 사용한다. 오래된 슬롯은 덮어쓴다. 여러 실행 세션의 파일은 자동 삭제하지 않는다.
- 정상 종료 시 대기 기록을 배출한다. 비정상 종료 시 마지막 버퍼/줄이 유실될 수 있다.
- GPU 쿼리는 준비된 결과만 읽고, 이전 프레임 결과를 frame_id로 연결한다. 종료 시 미완료 쿼리는 기다리지 않는다.
- 실행 폴더 쓰기 실패 시 파일 로그 대신 콘솔 요약만 제공한다.

Visual Studio 프로젝트 속성 → 디버깅 → 환경 또는 실행 전 PowerShell 환경변수로 제어한다.

| 환경변수 | 기본값 | 의미 |
|---|---|---|
| SG_PROFILE | 1 | 0이면 계측/파일 기록 비활성화 |
| SG_PROFILE_DETAIL | 0 | 1이면 빈번한 변환/충돌의 세부 CPU 시간도 측정 |
| SG_PROFILE_GPU | 1 | 0이면 GPU 타이머만 끔. 미지원 환경도 자동 비활성 |
| SG_UNCAPPED | 0 | 1이면 GLUT 16 ms 타이머 대신 idle 렌더 루프. 고정 게임 업데이트는 60 Hz 유지 |

SG_UNCAPPED는 VSync/드라이버 제한을 해제하지 않는다. VSync 대기는 present_wait에서 확인한다. 무제한 모드는 전력 사용량이 늘 수 있다. 환경변수는 실행 시작 전에 설정한다.

## AI가 읽는 스키마 v1

각 줄은 독립적인 JSON이다. 같은 파일 접두사의 4개 슬롯을 함께 전달하면 된다. 슬롯 번호는 시간 순서가 아니므로 frame_id로 정렬한다. 세션을 섞지 않는다.

- session: 빌드 종류, GPU/드라이버 문자열, 상세 계측 여부, 타이머 설정, 보존 용량.
- frame: frame_id, time_since_start_ms, warmup, frame_interval_ms, cpu_inclusive_ms, cpu_scope_calls, counters, draw_calls_by_pass.
- gpu_pass: frame_id, pass, gpu_ms. 해당 frame 이벤트보다 뒤에 기록될 수 있다.
- session_end: 종료 시 미완료 GPU 쿼리 수.
- logger_dropped_records_total: 큐에서 빠진 기록의 누계. 0이 아니면 불완전한 표본이다.

시간 단위는 **ms**, 용량은 **bytes**, 개수는 정수다. frame_interval_ms는 이전 Present 완료부터 이번 Present 완료까지이므로 업데이트·스케줄러 대기·VSync까지 포함한다. 첫 프레임은 null이다. 첫 60프레임은 warmup=true이며, 레벨 전환/창 크기 변경의 비용은 자동 제외하지 않는다.

CPU 주요 구간:

- game_update, scene_sync, residents, enemies, navigation, combat, interaction, world_generate
- scene_transform, collision (상세 모드에서만 시간 측정; 작업량 카운터는 기본 모드에서도 기록)
- static_geometry, dynamic_geometry, geometry_resolve, frustum_culling, buffer_upload
- ui_collect, ui_submit, glyph_raster_upload, shader_compile_link, render_targets
- shadow_submit, world_submit, particle_submit, bloom_submit, composite_submit
- render, present_wait, gpu_query_poll, log_enqueue

CPU 구간은 **포함 시간**이다. 예: render 안에 ui_collect, 그 안에 glyph_raster_upload가 들어간다. 구간들을 합해서 전체 시간으로 해석하지 않는다. calls=0인 구간의 0ms는 미실행 또는 상세 계측 비활성화이지 '공짜 작업'이 아니다. log_enqueue는 다음 프레임에 기록한다. 마지막 렌더 이후 업데이트 시간은 다음 frame이 없으면 프레임 통계에 포함되지 않는다.

GPU 패스: shadow, world, particles, bloom, composite, ui. CPU의 제출 시간과 GPU 시간을 구분한다. GPU 패스 값에는 해당 쿼리 범위의 업로드/명령 공급 지연이 영향을 줄 수 있다. GPU 누락은 0ms로 채우지 않는다. UI가 숨겨져도 빈 패스가 측정될 수 있다.

주요 카운터:

| 필드 | 해석 |
|---|---|
| draw_calls / draw_calls_by_pass | GL API 호출 수. arrays + instanced + immediate + multi의 합 |
| multi_draw_subdraws | MultiDraw 안에 들어간 청크 범위 수 |
| submitted_vertices | 인스턴스 수를 곱한 제출 정점 수. 최종 픽셀/고유 정점 수가 아님 |
| gpu_upload_bytes | VBO/인스턴스/UI와 글자/입자 텍스처 업로드 바이트. 무데이터 렌더 타깃 할당은 제외 |
| transform_cache_hits / misses | 부모 조회도 포함한 행렬 캐시 접근 |
| collision_queries / collider_tests / navigation_nodes | 충돌 조회·검사 후보·탐색 노드 작업량 |
| visible/culled_instance_submissions / chunk_submissions | 그림자와 월드 각각의 제출 판정 횟수. 고유 객체 수가 아님 |
| ui_quads / ui_batches / glyph_cache_misses | 문자도 quad로 계산. 최초 표시 때 글자 캐시 미스 가능 |
| cached_gpu_models / cached_model_vertex_bytes | GPU 인스턴스용 모델 캐시. 전체 CPU 메모리/VRAM 사용량은 아님 |
| static_chunks / static_chunk_vertex_bytes | 정적 배경 버퍼 규모 |
| glyph_atlas_bytes / render_target_estimated_bytes | 글자 아틀라스와 렌더 타깃의 저장 크기/추정치. 드라이버 내부 할당 제외 |
| frame_width_px / frame_height_px / world_seed / paused | 비교 조건. 최소화·백그라운드·정지 표본은 구분 |
| gpu_timing_enabled / gpu_query_dropped | GPU 시간 사용 가능 여부와 쿼리 풀 손실 |

## 로그 요약

게임을 종료한 후 프로젝트 루트 PowerShell에서 해당 세션의 실제 파일 접두사를 지정한다.

```powershell
$profileFiles = (Get-ChildItem '.\x64\Release\Logs\profile-실제시각-실제PID-*.jsonl').FullName
.\Tools\Analyze_Profile.ps1 -Path $profileFiles
```

분석 스크립트는 파일을 수정하지 않고 JSON 요약을 출력한다. 기본적으로 warmup/paused 프레임을 제외한다. 필요하면 -IncludeWarmup / -IncludePaused를 사용한다. CPU별 평균/p95/최대, GPU 패스별 표본 수/coverage, 작업량, 손실 기록을 제공한다. 중간 슬롯 누락·회전·손실 때문에 전체 실행의 요약이 아닐 수 있다.

AI 분석 요청 예:

> 동일한 x64 Release, 해상도, world_seed, 플레이 경로의 전후 로그다. warmup/paused를 제외하고 frame_interval_ms p95, CPU 포함 시간의 중복, GPU 표본 coverage를 고려하라. 병목 후보와 근거 필드를 제시하고, 관측과 추정을 구분하라. draw_calls만으로 개선을 단정하지 말라.

## 향후 계측 추가 규칙

현재 계측은 기존 주요 게임·렌더 경로를 다룬다. 아직 없는 저장/오디오/월드 스트리밍, OS 스케줄링, 모든 힙 할당, 드라이버 내부 병목까지 자동 추적하는 범용 프로파일러는 아니다.

새 시스템은 Profiler.h의 CpuMetric/PerfCounter와 Profiler.cpp의 이름 배열을 함께 확장하고 정의·단위를 문서화한다. CPU 범위에는 CpuScope, 횟수에는 Add, 프레임 상태에는 Set을 사용한다. 새 GL 호출은 DrawCallCounter로 감싼다. 새 GPU 패스는 RenderPass와 passNames에 추가하며 GpuScope를 중첩하지 않는다. 범위 종료는 frame 기록 전에 일어나야 한다. 메인/렌더 스레드 전용 수집 API이므로 작업 스레드에서 직접 Add/CPU를 호출하지 않는다.

## 사용자 확인

이번 변경은 게임 빌드·실행 및 런타임 성능 측정을 하지 않았다.

1. x64 Debug로 기능 확인 후 x64 Release로 성능을 비교한다.
2. 주민·플레이어 걷기/회전/피격색, 몬스터·드롭·공격 표시, 부모 변환/숨김을 확인한다.
3. 지도 가장자리·카메라 줌·그림자·물/불·튜토리얼 전환에서 컬링 누락을 확인한다.
4. 한글 대화/메뉴/미니맵의 배치 순서·크기·글자 누락을 확인한다.
5. JSONL 생성과 즉시 모드 호출 0, UI 배치 수, 업로드량을 확인한다. 새로 빌드한 실행 파일인지 확인한다.
6. SG_UNCAPPED=1로 처리량을 비교하되 같은 VSync 설정을 유지한다. SG_PROFILE=0과도 비교하여 계측 비용을 확인한다.
7. SG_PROFILE_DETAIL=1은 짧은 진단에 사용한다. 일반 성능 비교에서는 같은 계측 설정을 유지한다.

CPU 회귀 테스트 소스를 추가했으며 실행하지 않았다. Visual Studio 개발자 명령 프롬프트에서 선택적으로 확인한다.

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\RenderBoundsTests.cpp SimpleGame\RenderBounds.cpp SimpleGame\SceneGraph.cpp SimpleGame\Profiler.cpp /Fe:RenderBoundsTests.exe
RenderBoundsTests.exe
```

SceneGraphTests에는 부모 이동·재부모화 후 자손 변환 회귀를 추가했다. 관련 실행 명령은 Actor_Scene_Graph.md를 따른다.

## 기린 주인공 계측

### 2026-09-26 충돌 캐시 개선

기존 Debug 로그 `profile-1790432962091-20272`의 179프레임(초기/일시정지 포함)에서 draw_calls는 48회였지만 residents 평균 30.916ms, game_update 평균 36.5701ms였다. 기본 필터를 통과한 프레임은 없어 정식 성능 기준선으로 사용할 수 없다. 이 수치는 기존 로그 관측이며 변경 후 측정값이 아니다.

주민 이동의 ClearSegment가 반복 호출하는 Blocks에서, 모든 충돌체의 부모 탐색·활성 상태·역행렬·반경 보정을 매번 조회하던 경로를 연속 메모리 스냅샷으로 캐싱했다. 같은 장면 상태의 다음 질의는 기존과 동일한 사각형/타원 판정만 수행한다. transform/active/부모/생성/삭제/충돌체 변경은 캐시를 무효화하며, 동일한 SetCollider 호출은 무효화하지 않는다. 표시 여부는 충돌 여부와 독립이다. 렌더링의 인스턴싱·청크·UI 배칭과 시각 품질은 유지한다.

추가된 스키마 v1 필드:

- CPU `collision_cache_refresh`: 실제 캐시 재구축 포함 시간. 기본 계측에서도 수집한다.
- `collision_cache_rebuilds`: 해당 프레임의 재구축 횟수.
- `collision_cache_entries_refreshed`: 재구축된 유효 충돌체 항목 수의 합계.

`collider_tests`는 여전히 실제 순회 항목 수다. 공간 분할은 아직 적용하지 않았으므로 O(충돌체 수) 판정은 남는다. 현재 무효화는 보수적으로 비충돌 Actor의 변환에도 반응한다. 다음 최적화는 위 카운터와 residents/scene_sync 로그에 근거해 결정한다.

지속 적용 체크리스트:

1. 새 모델은 ModelCache/InstanceQueue, 정적 지형은 ChunkQueue, UI는 기존 배칭 경로를 재사용한다. 프레임마다 모델을 재생성하거나 GL 즉시 모드를 추가하지 않는다.
2. 충돌 데이터는 SceneGraph API로 변경한다. 캐시를 별도로 수정하거나 Actor 변환/부모 변경의 무효화를 생략하지 않는다.
3. 같은 x64 Release·지도·해상도·이동 경로로 60프레임 이후 비일시정지 로그를 수집한다. 전후 SG_UNCAPPED/SG_PROFILE 설정도 맞춘다.
4. Analyze_Profile.ps1로 frame_interval_ms p95, residents, scene_sync, collision_cache_refresh, 업로드량과 GPU coverage를 비교한다. 부족한 표본에 필터 해제를 적용한 수치는 진단용으로만 표기한다.
5. Tests/SceneGraphTests.cpp의 충돌 캐시 무효화 회귀 테스트를 기능 변경 시 유지한다. 이번 변경에서 테스트 소스는 추가했지만 빌드·실행하지 않았다.

스키마 v1에 추가된 CPU 구간: model_factory, giraffe_movement, neck_action.
카운터: model_factory_cache_hits/misses(기린 CPU 모델 캐시), neck_trigger_events(공격 모션 최대점 도달), neck_target_hits(유효한 채집/공격 대상 수). 2026-09-27부터 모션은 스케일 확장 대신 Pitch 숙이기다. 이벤트 수·단위는 동일하며 이전 세션과 비교할 때 모션 변경을 고려한다. 클릭 후보 선택은 interaction, 클릭 지점 이동은 giraffe_movement에서 계측한다. 모델 생성과 GPU 업로드 캐시는 유지한다.
기존 model_cache_hits/misses는 GPU 인스턴스 메시 캐시이므로 구분한다. 반복 기린 모델 요청에서 CPU 캐시 miss가 증가하지 않는지, 클릭 이동 중 navigation 비용이 과도하지 않은지 확인한다.

## 효과음

`audio_effect_submit`은 재생되는 단발 효과음의 PCM 감쇠와 Windows 오디오 큐 제출 시간을 ms로 기록한다. WAV 음량 보정은 로드할 때 한 번만 수행한다. 세계 효과음은 플레이어와 발생 위치의 XZ 거리를 기준으로 2.5단위 이후부터 부드럽게 줄고, 18단위부터 제출하지 않는다.
