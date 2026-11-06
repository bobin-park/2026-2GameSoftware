# 채집물 본체만 남긴 v02

사용자가 표시한 바닥 부분에 맞춰 식물 섬유·점토·버섯의 `Organic earth patch`와 `Soft moss`를 제거했다.
각 컬렉션에서 흙판 1개와 이끼 5개씩, 총 18개 객체를 제거했으며 v01 원본은 보존했다.

- 원본: `Woodland_Gatherables_v02.blend`
- 비교 렌더: `Renders/01_no_bases.png`
- 재현: `Tools/Blender/prepare_gatherables_v02.py`
- 게임용 내보내기: `Tools/Blender/export_gatherables_v01.py`

바닥판 제거로 본체가 커지지 않도록 기존 정규화 배율을 컬렉션 속성에 보존하고,
본체의 최저점을 0으로 내려 지면에 맞췄다. 점토의 흙빛 본체와 버섯 줄기, 식물 잎은 유지한다.
비교용 스튜디오 바닥·글자·조명은 Presentation_NOT_EXPORT에 있으며 게임/아이콘에는 포함하지 않는다.
게임 배포 메시와 아이콘을 갱신했고 실제 로더 검사 43개를 통과했다. 게임 화면 확인은 별도다.
