# Blender 환경 재질 2b — 강조된 질감 (2026-10-26)

> 사용자 후속 확인: 강조된 재질이 게임에 잘 적용됨. FPS/모든 플레이 항목의 확인을 뜻하지 않는다.
> 다음 2c 골격 전달을 연결했다. 현행 스킨 범위/검증은 Blender_Skeletal_Pilot.md 참고.

사용자가 시험 나무·바위의 **외형 정상**을 확인하고, 표면 표현 **2번(강조된 질감)**을 선택했다.
낮밤·청크·일시정지·실제 게임 성능까지 사용자 확인을 받은 것은 아니다.
1920×1080·60FPS는 목표이며, 생존/보스 우선·주민 마지막 제작 순서를 유지한다.

## 적용 범위

- 나무·바위의 위치/법선/정점색/바람 가중치와 삼각형 수는 v1과 **정확히 동일**하다.
- 껍질의 갈라짐·옹이, 바위의 층리/균열·불규칙한 입자 요철을 강조한다.
  잎맥·이끼의 요철은 더 낮은 강도로 두고 과도한 금속/플라스틱 광택은 피한다.
- UV·MikkTSpace 접선/부호·4종 재질 ID와 BaseColor/NormalGL/Height/Roughness를 게임에 연결했다.
- 색 맵을 선형 평균 .5의 중립 변조 맵으로 만들고 sRGB로 명시적으로 인코딩한다.
  GL에서 디코딩해 정점색의 고유 색감/평균 밝기를 유지하며 기존 조명·근사 gamma/후처리는 바꾸지 않는다.
- 노멀은 높이 미분으로 생성했다. 고해상도 조각 베이크가 아니다. 범프는 픽셀 법선만 바꾸며
  실루엣·충돌·채집 범위·BFS·청크 ID·세이브를 변경하지 않는다. parallax/displacement는 없다.
- 공유 VBO·모델별 인스턴싱·기존 World GPU 범위를 재사용한다. 초기화 1회 로드/업로드하며
  프레임별 파일 I/O·모델 재생성·개별 청크 GPU 캐시는 없다.
- 캐릭터·아이템·열매·사망 가방은 기존 2D다. 다른 6종 환경 기본형과 물은 정점색만 사용한다.
- 뼈/스킨/클립 런타임 재생은 **다음 2c**다. 2단계 전체 완료로 표시하지 않는다.

## 산출물과 fallback

- 새 편집 원본: `Art/Blender/MaterialPilot_v03/Forest_Materials_Emphasized_v03.blend`.
  기존 메시/11본 바람 리그와 새 재질 노드·packed 이미지 16장을 포함한다.
  `Textures/`에도 4재질 × BaseColor/NormalGL/Height/Roughness PNG를 둔다.
- 기존 `StylePilot_v02` .blend/맵과 v1 메시/미리보기는 덮어쓰거나 삭제하지 않는다.
- 배포 폴더: `SimpleGame/Assets/Models/Environment_v2/`. 메시 2개, `material_settings.sgmat`,
  채널 결합 PNG 8개, `manifest.json`을 빌드 후 실행 파일 옆 Assets에 복사한다. cwd/Art를 탐색하지 않는다.
- v2 메시 실패→v1→절차식 기본형 순서로 fallback한다. 재질 실패는 메시를 없애지 않고 정점색으로 표시한다.
  로더는 임시 데이터 검증 뒤 적용한다. 삼각형은 나무 5,977/바위 2,985, 정점 합계 26,886이다.
- 외부 라이브러리/모델/텍스처는 추가하지 않았다. 기존 Windows WIC/OpenGL과 Blender의 numpy를 사용한다.
  새 이미지/패턴은 자체 생성이며 참고 게임 리소스를 복제하지 않았다.

## 메시 v2 규약

기존 `SGMESH1\0` 컨테이너의 32-byte 헤더에서 **version=2, stride=68**을 명시한다.
v1(version=1/stride=40)도 읽고 재질 ID를 -1로 확장한다. 미지원 조합은 거부한다.

| float offset | 항목 |
|---:|---|
| 0 | 위치 XYZ 3 |
| 3 | 단위 법선 XYZ 3 |
| 6 | display RGB 3 |
| 9 | sway 1 |
| 10 | UV 2 |
| 12 | 단위 접선 XYZ + 부호 4 |
| 16 | 재질 layer 1: 껍질0/잎1/돌2/이끼3 |

기존 유한값·개수·용량·체크섬·접지·퇴화 검사에 UV 절댓값≤64, 단위/직교 접선,
부호 ±1, 정수 재질 ID 0~3, 한 삼각형의 동일 layer 검사를 추가했다.
Blender→게임 회전과 반전 winding/접선 부호를 보정한다. 셰이더는 비균일 배율의
법선 역전치/접선 선형 변환과 반전 행렬 부호를 반영한다.
물은 별도 **LakeVertex 36 bytes** 그대로며 새 속성 8~11을 끄고 material=-1로 둔다.

## 재질·색 공간·GPU

`material_settings.sgmat`은 little-endian 96 bytes다. 헤더 32 bytes 순서는
magic `SGMAT1\0\0`(8)/version(1)/한 변 해상도(1024)/layers(4)/payload_bytes(64)/FNV1a64 체크섬이다.
payload는 layer별 float4 normal strength/bump UV scale/color contrast/specular다.
유한·비음수와 상한 2/.05/2/.25, 해상도 64~1024의 2의 거듭제곱을 검사한다.
경로는 descriptor에서 받지 않고 고정된 layer 이름만 사용한다.

| 재질 | 노멀 | 범프 | 색 대비 | 반사 |
|---|---:|---:|---:|---:|
| 껍질 | 1.00 | .0100 | 1.25 | .12 |
| 잎 | .26 | .0015 | .55 | .08 |
| 돌 | 1.15 | .0140 | 1.35 | .12 |
| 이끼 | .45 | .0040 | .75 | .04 |

- 맵은 1024² PNG 8장, 공유 texture array 2개 × 4층이다.
- `*_color_rough.png`: RGB=sRGB 중립 변조, A=선형 roughness. GL_SRGB8_ALPHA8(알파 gamma 변환 없음).
- `*_normal_height.png`: RGB=OpenGL +Y 접선 노멀, A=선형 height. GL_RGBA8, Non-Color.
- 알파는 투명도가 아닌 데이터다. Blender CHANNEL_PACKED·WIC straight RGBA를 사용하며 premultiply하지 않는다.
- WIC 행을 뒤집어 Blender/OpenGL v=0 아래쪽과 맞춘다. normal green을 임의 반전하지 않는다.
- GL_REPEAT·선형 mip 필터, 초기화 시 전체 mip 생성. PNG 차원/프레임 수/컨테이너 검증 뒤 업로드한다.
- normal/height는 gamma 변환하지 않는다. 높이 중앙 차분은 화면 footprint에 맞춘 UV 간격으로 샘플한다.
  근접 시 최소 4 texel 차분 간격으로 8-bit height의 계단형 줄무늬를 억제한다.
  돌 요철은 연속적인 불규칙 높이에서 노멀을 생성해 기존 8-bit 높이의 양자화 선을 증폭하지 않는다.
- sampler unit 7/8만 사용하고 스프라이트 0~6 바인딩을 건드리지 않으며 active unit 0으로 돌린다.
- 상주 이미지 base+mip 합계 **44,739,232 bytes**(드라이버 오버헤드 제외)다. 삼각형/배치 구조는 같아도
  정점 stride·샘플링 비용·상주량은 증가하므로 FPS 개선을 주장하지 않는다.

## 재생성·검증

프로젝트 루트에서 실행한다. 재생성은 새 v03/v2의 동일 이름 산출물을 덮어쓰므로 수동 편집본은 먼저 별도 이름으로 보관한다.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/build_environment_materials.py
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/validate_environment_materials.py -- --render
.\Tests\Run_Environment_Import_Validation.cmd
.\Tests\Run_Environment_Material_Render.cmd
```

cmd는 `build-only`로 컴파일만 할 수 있다. GL 검사는 별도 숨김 창/Framebuffer로 실제 Environment3D와 게임 후처리
셰이더를 사용한다. 게임 전체를 실행하거나 기존 실행 파일·저장·사용자 창을 조작하지 않는다.
Assets는 `Tests/Validation-EnvironmentMaterialGL/`에 복사하며 원본을 이동/변조하지 않는다.

Blender `validation.json`은 v1 대비 형상/색/바람 일치, UV/접선/layer, PNG 채널·단위 노멀·중립색을 검사한다.
`Renders/01_materials_overview.png`·`02_bark_detail.png`·`03_rock_detail.png`는 Blender 재수입 이미지다.
`04_engine_materials.png`·`05_engine_vertex_baseline.png`는 별도 GL 테스트의 재질 on/표면 효과 off 비교다.
실제 셰이더 출력이지만 **게임 플레이 화면이나 성능 측정은 아니다**.

최종 확인: CPU 63건·기존 환경/아이템 분류 회귀, Blender 58건 통과. 원본 v02 .blend SHA-256 유지.
실제 GL 검사에서 셰이더 compile/link·4층 맵 로딩과 normal/bump/color/specular 각 항목의 픽셀 변화,
같은 시각의 동일 출력·시각 변경의 바람 변화·물의 별도 정점 형식·스프라이트 텍스처 바인딩 유지·해제를 확인했다.
MSVC /Zs 구문 검사·clang-format·프로젝트 XML도 통과했다. 정적 GLEW 테스트 링크의 vc120.pdb 누락 경고는
기존 라이브러리 디버그 심볼에 한정되며 GL 테스트 실행은 통과했다. 게임 빌드의 결과를 대신하지 않는다.

## 사용자 게임 확인

게임 전체 빌드/실행과 동일 조건 Release 성능 측정은 수행하지 않았다.

1. x64 Debug 재빌드. 콘솔 `environment_mesh_loaded ... version=2` 2줄과
   `environment_material_loaded layers=4 size=1024 texture_bytes=44739232`를 확인한다.
2. 껍질/바위 요철·색감 유지·이끼 무광·잎맥을 확대/축소·낮밤에서 확인한다.
3. 호수·미리보기 tint/반투명·아이콘, 채집·충돌·청크 재방문·저장이 유지되는지 확인한다.
4. 같은 x64 Release·1920×1080·seed/줌/동선에서 CPU/GPU World·업로드·상주량과 frame_interval_ms p95를 비교한다.
   `environment_material_layers=4`/`environment_texture_bytes=44739232`는 로딩 지표이며 60FPS 판정이 아니다.

다음 제작은 2c 골격·스킨·클립의 최소 시험 경로다. 주민 제작이나 최종 보스 아트로 건너뛰지 않는다.
