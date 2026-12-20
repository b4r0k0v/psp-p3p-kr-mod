# PSP 한국어판 개발 도구

대상은 UCKS45140 v1.00이다. 아래 명령은 저장소 루트에서 실행한다.

## 기능별 검증

기능을 수정할 때는 해당 그룹 파일부터 읽는다. 그룹 이름은 파일명과 같다.

| 기능 | 검증 파일 |
| --- | --- |
| 메뉴 입력과 설정 변경 | [menu](checks/menu.py) |
| 세이브 확장과 새 게임 초기화 | [save](checks/save.py) |
| 전투 후 페르소나 복귀와 행동 전 재변경 | [persona](checks/persona.py) |
| 아이템 드롭, 벤치 경험치, 경험치 분배 | [rewards](checks/rewards.py) |
| 컨디션과 스태미나 | [condition](checks/condition.py) |
| 스킬 카드 복제 대기와 대상 선택 | [shrine](checks/shrine.py) |
| 합체 스킬 계승 타입 | [fusion](checks/fusion.py) |
| 커뮤 호감도 판정 | [affinity](checks/affinity.py) |
| 애널라이즈 즉시 완료 | [analyze](checks/analyze.py) |
| 셔플 타임 수동 선택 | [shuffle](checks/shuffle.py) |
| 황금 섀도 필드 인식 차단 | [golden_shadow](checks/golden_shadow.py) |
| 전투 동료 작전 기본값 | [tactics](checks/tactics.py) |
| 약한 섀도 도주 효과음 교체 | [shadow_flee_se](checks/shadow_flee_se.py) |
| 커뮤 목록과 즉시 이동 | [commu](checks/commu.py) |

```bash
python3 tools/check_hooks.py --list
python3 tools/check_hooks.py build/latest.iso --only save,persona
python3 tools/check_hooks.py build/latest.iso
```

검증기는 ISO에 삽입된 코드와 기본값 `build/mod/hooks.elf`의
`.text`가 일치하는지 확인한다. 다른 빌드를 검사할 때는 `--payload 경로`로
해당 ELF를 지정한다. 각 검증은 `0`과 `0x08804000`에서 모의 실행한다.
PPSSPP에서의 실제 화면과 입력은 별도로 확인한다.

## 작업별 시작점

| 작업 | 먼저 읽을 파일 |
| --- | --- |
| 훅 위치, 원본 명령어, 대체 심볼 | [common/ucks45140.py](common/ucks45140.py) |
| EBOOT 패치, 해시 검사, ISO 생성 | [build_iso.py](build_iso.py) |
| ISO 경로 탐색, ELF 섹션과 심볼 | [common/iso9660.py](common/iso9660.py), [common/elf.py](common/elf.py) |
| 검증용 재배치와 MIPS 명령어 | [checks/runner.py](checks/runner.py) |
| 검증 그룹 등록과 실행 | [check_hooks.py](check_hooks.py) |
| 효과음 추출과 변환 | [gen_shadow_flee_se.py](gen_shadow_flee_se.py) |
| PPSSPP 통신 | [common/ppsspp.py](common/ppsspp.py) |
| 화면 캡처와 실시간 보상 실험 | [capture_ppsspp.py](capture_ppsspp.py), [debug_battle_rewards.py](debug_battle_rewards.py) |
| 한글 문자열 검색과 Ghidra 함수 분석 | [scan_game_text.py](scan_game_text.py), [InspectFunctions.java](InspectFunctions.java) |

새 훅의 검증을 추가할 때는 해당 그룹 파일에 검증 함수를 작성하고
`GROUPS`에 등록한다. 원본 코드의 점프를 재배치해야 하면 `runner.py`의
`TEST_SITES`에도 훅 심볼을 추가한다.

## 새 ISO 빌드와 전체 검증

PSPDEV와 아래 경로에 준비한 원본 ISO 사본 및 복호화 EBOOT 사본을 사용한다.
출력은 아직 존재하지 않는 경로로 지정한다.

```bash
make
python3 tools/build_iso.py \
  --original build/xdelta-verify/original.iso \
  --decrypted build/xdelta-verify/EBOOT.BIN \
  --output build/check.iso
python3 tools/check_hooks.py build/check.iso
```

PPSSPP 도구는 Windows에서 확인한 디버거 주소와 포트를 `--host`, `--port`로 받는다.
실시간 보상 실험은 중단점과 레지스터를 변경할 수 있으므로 사본에서 실행한다.
