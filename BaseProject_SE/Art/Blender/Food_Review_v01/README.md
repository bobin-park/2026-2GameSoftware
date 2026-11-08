# 바나나·미역·요리 2종 외형 검토

Blender 독립 원본 4개를 같은 조명에서 렌더해 `comparison.png`로 비교한다.
왼쪽부터 바나나, 미역, 버섯 미역 수프, 구운 바나나 꼬치다.

| 리소스 | 독립 원본 폴더 | 표현 |
|---|---|---|
| 바나나 | Resources/Banana_v01 | 세 개의 곡선 열매, 연결 줄기, 껍질 능선과 익은 색 변화 |
| 미역 | Resources/Seaweed_v01 | 잎 가장자리 굴곡, 접힌 엽체와 중앙 줄기, 흙판 없는 뿌리 |
| 버섯 미역 수프 | Resources/MushroomSoup_v01 | 승인 점토 냄비의 독립 사본, 국물, 버섯 단면과 미역 |
| 구운 바나나 꼬치 | Resources/BananaSkewer_v01 | 바나나 조각, 밝은 단면, 구운 자국과 뾰족한 나무 꼬치 |

기존 자산에 맞춘 따뜻한 황토·크림·올리브 색과 절차적 색 변화·거칠기·범프를 사용한다.
모든 리소스는 편집 가능한 메시·UV·재질과 정면/후면 검토 이미지를 포함한다.
수프 용기는 기존 ClayPot_v01을 복사해 사용하며 승인 원본을 덮어쓰지 않는다.
별도 흙판·받침대·검토용 바닥은 게임용 본체 컬렉션에 포함하지 않는다.

외형 승인 후 게임용 감량 메시와 UI 아이콘을 내보내고 기존 아이템 표시를 연결했다.
적용 경로와 검증 경계는 `Docs/Food_Props_v01.md`를 따른다. 게임 실행 확인 전이다.
새 제작법·음식 효과·채집/배치·저장 규칙은 변경하지 않는다.
메시 재개방, 유한 좌표, UV와 재질 검사는 게임 실행·성능 검증을 대체하지 않는다.

재생성: Blender background로 `Tools/Blender/build_banana_prop.py`, `build_seaweed_prop.py`,
`build_mushroom_soup_prop.py`, `build_banana_skewer_prop.py`를 실행한 뒤
`render_food_props_review.py`로 비교 이미지를 만든다. 각 스크립트는 자기 리소스 폴더의 동일 이름 결과를 갱신한다.
