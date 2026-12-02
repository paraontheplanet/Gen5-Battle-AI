# 전투 AI 통합 CP07 · 사용자 보호판 실게임 확인

2026-11-28 (America/Los_Angeles). 사용자가 올린 PWT_R16_SlushRush.zip의 보호 랭크업 적용 NDS와 세이브로 시험했다. 원본 NDS·세이브는 입력 SHA와 마지막 재해시가 일치했다. 실제 사용자 ROM은 수정된 설치기로 별도 사본을 만들었으며, 최종 시험 사본 SHA-256은 9d7a6051b829f9dc93fe61c81d498c25ec9ba2cd30e833e659bee58cfc190c15다. 원복본은 원본과 바이트가 동일하다. 기존 파일 663개와 y9 행 343개, a256, 기술·종·AI 스크립트 NARC 지문을 대조했다.

- DeSmuME 0.9.12에서 사용자 세이브 로드, PWT 신오 리더스 싱글 3:3 맥실러전, 상대 유턴, 기절 뒤 후속, 전투 종료와 플레이어 승리 화면까지 확인했다. 경기 종료 직전 읽기 전용 진단에서 실제 후보 170 훅 바이트와 기술 선택 10회, 입력 처리 10회를 확인했다. 게임 상태 작성이나 조작용 치트를 사용하지 않았다. 경기 종료 후 에뮬레이터 리셋과 원래 세이브 재로딩도 확인했다.
- melonDS 1.0 e099cfdc5a38141135e9d5747bebae8f640978c4에서도 같은 NDS와 세이브로 신오 리더스 싱글 배틀에서 한 턴을 실행해 두 번째 기술 선택 화면까지 확인했다. 별도 세션에서 상대와 전투 난수는 달라졌다. 이전 설치기에서 난 ARM9 예외는 수정본 시험에 발생하지 않았다.
- 이번 게임 실행은 ROM 설치·세이브 로드·3:3 배틀 흐름을 확인한 범위다. 각 신기능의 조건별 시험은 CP04의 집중 및 기존 AI 회귀 결과를 보면 된다. 물리 DS는 이번 검사에 포함되지 않는다.
- 기존 보호판 ROM 설치 시 실사용 배치를 고친 시험 패치 배포 ZIP PWT_R16_Battle_AI_Test_Patch_2026-11-28.zip / libfile_2f31d43c98388191bdcc16b6f412571d / file_0000000062dc81f59def1794e2b006d8 / v0 / 51,470바이트 / SHA-256 5bc9a3cf105a4a7da38bf78194734255db7c936d42e011caed6f0ada7c343e32. 패치 본체는 CP04와 정확히 같은 overlay 170이다. 기습 데이터 이관과 뿔찌르기 복원은 별도 작업에서 통합한다.

## 검증 재현

CP04 위에 CP05, CP06, CP07 순으로 푼다. 사용자 입력은 CP05의 안내를 따른다. 수정한 설치기는 repaired/release의 것을 사용한다. verify_rom.py --repaired, check_live.py, evidence/runtime_evidence.json을 대조한다. evidence/repaired/110_return_from_match.png가 승리 화면이고 112_reloaded_after_win.png가 리셋 뒤 로드다. replay/repaired/second_command.png는 melonDS의 다음 턴 화면이다. 예전 설치기로 실패한 기록과 배치 대조도 CP06에서 이어 보존한다.

입력 재현용 명령은 replay/desmume_full_match.txt, replay/desmume_reload.txt, replay/battle_start_commands.txt다. 동일 세이브에서 다시 열어도 코어 시계와 난수에 따라 상대나 행동이 바뀔 수 있다. 차이가 나면 화면으로 확인하며 입력한다. 시험 배치 메타데이터가 정확히 같은지 replay/ablate_placement.py와 verify_rom.py에 정의된 SHA 비교로 확인할 수 있다. 전체 ROM 및 세이브 본체는 사용자 제공 ZIP에서 읽는다.
