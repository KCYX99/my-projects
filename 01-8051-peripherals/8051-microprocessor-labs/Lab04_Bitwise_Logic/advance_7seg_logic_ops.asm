; ==============================================================================
; 微處理機實驗 Lab 4 進階題：七段顯示器位元邏輯運算 (Bitwise Logic Operations)
; 硬體配置：4x4 矩陣鍵盤接在 P2 (低電位掃描)，共陽極七段顯示器接在 P1
; 按鍵定義：0~9 為輸入數字，A = AND 運算，B = OR 運算，C = NOT 運算，E = '=' (執行計算)
; ==============================================================================

        ORG     0000H              ; 程式從記憶體位址 0000H 開始執行
        LJMP    INIT               ; 長跳轉至初始化區段

; --- 記憶體變數定義 (RAM 空間配置) ---
CURRENT_PAT     EQU     30H        ; 將位址 30H 命名為 CURRENT_PAT，用來儲存運算元 1 或目前的顯示圖案
OP2_PAT         EQU     31H        ; 將位址 31H 命名為 OP2_PAT，用來儲存運算元 2 的圖案
OP_MODE         EQU     32H        ; 將位址 32H 命名為 OP_MODE，記錄運算子狀態 (0=無, 1=AND, 2=OR, 3=NOT)

INIT:
        MOV     CURRENT_PAT, #0FFH ; 初始將運算元 1 設為 0FFH (共陽極，1 為暗，即全暗)
        MOV     OP2_PAT, #0FFH     ; 初始將運算元 2 設為 0FFH (全暗)
        MOV     OP_MODE, #0        ; 初始運算模式設為 0 (代表尚未選擇任何運算子)
        MOV     P1, #0FFH          ; 將 P1 輸出全 1，關閉所有七段顯示器的 LED 段

; --- 4x4 矩陣鍵盤低電位掃描迴圈 ---
SCAN_KEY:
        MOV     R0, #0             ; 初始化按鍵索引值 R0 為 0 (對應鍵盤的 16 顆按鍵：0 ~ 15)
        MOV     R1, #4             ; 設定列掃描計數器 R1 為 4 (準備掃描 4 條列線)
        MOV     R2, #11110111B     ; 設定初始掃描信號：P2.3 輸出 0 (從第 0 列開始掃描)

ROW_LOOP:
        MOV     A, R2              ; 將目前的掃描信號載入累加器 A
        MOV     P2, A              ; 將掃描信號輸出至 P2 埠，導通特定的一列
        JNB     P2.7, KEY_HIT      ; 檢查第 1 行 (P2.7)，若為低電位 (按鍵按下) 則跳轉至 KEY_HIT 處理
        INC     R0                 ; 若沒按下，按鍵索引值 R0 加 1
        JNB     P2.6, KEY_HIT      ; 檢查第 2 行 (P2.6)，若為低電位則跳轉至 KEY_HIT
        INC     R0                 ; 若沒按下，按鍵索引值 R0 加 1
        JNB     P2.5, KEY_HIT      ; 檢查第 3 行 (P2.5)，若為低電位則跳轉至 KEY_HIT
        INC     R0                 ; 若沒按下，按鍵索引值 R0 加 1
        JNB     P2.4, KEY_HIT      ; 檢查第 4 行 (P2.4)，若為低電位則跳轉至 KEY_HIT
        INC     R0                 ; 若沒按下，按鍵索引值 R0 加 1
        RR      A                  ; 將掃描信號向右旋轉一格 (例如 11110111B 變成 11111011B，切換掃描下一列)
        MOV     R2, A              ; 將換列後的掃描信號存回 R2
        DJNZ    R1, ROW_LOOP       ; 若 4 列還沒掃完，跳回 ROW_LOOP 繼續掃描
        SJMP    SCAN_KEY           ; 若 4 列皆無按鍵按下，跳回 SCAN_KEY 重新開始新的一輪掃描

; --- 按鍵觸發分類處理區段 ---
KEY_HIT:
        CALL    DEBOUNCE           ; 確定有按鍵按下，呼叫副程式消除機械彈跳雜訊 (25ms)

        ; 檢查是否為功能鍵 (A, B, C, E)
        CJNE    R0, #3, CHECK_B    ; 檢查按鍵索引是否為 3 (按鍵 'A')，不是則跳至 CHECK_B 繼續檢查
        SJMP    SET_AND            ; 是按鍵 'A'，跳轉至設定 AND 運算模式

CHECK_B:
        CJNE    R0, #7, CHECK_C    ; 檢查按鍵索引是否為 7 (按鍵 'B')，不是則跳至 CHECK_C
        SJMP    SET_OR             ; 是按鍵 'B'，跳轉至設定 OR 運算模式

CHECK_C:
        CJNE    R0, #11, CHECK_E   ; 檢查按鍵索引是否為 11 (按鍵 'C')，不是則跳至 CHECK_E
        SJMP    SET_NOT            ; 是按鍵 'C'，跳轉至設定 NOT 運算模式

CHECK_E:
        CJNE    R0, #14, CHECK_DIGIT ; 檢查按鍵索引是否為 14 (按鍵 'E'，代表 '=')，不是則跳至數字檢查區
        SJMP    DO_CALC            ; 是按鍵 'E'，跳轉至執行計算區段

; --- 處理數字按鍵輸入 (0 ~ 9) ---
CHECK_DIGIT:
        MOV     DPTR, #KEY_TABLE   ; 將資料指標指向字型碼表格的開頭
        MOV     A, R0              ; 將按下的按鍵索引值放入累加器 A
        MOVC    A, @A+DPTR         ; 查表：依據索引值抓取對應的七段字型碼
        CJNE    A, #0FFH, VALID_NUM; 檢查抓出的字型碼是否有效 (非 0FFH)，有效則跳至 VALID_NUM
        SJMP    RELEASE_AND_RET    ; 若是未使用的按鍵 (如 D, F 回傳 0FFH)，直接忽略並跳轉至等待按鍵放開

VALID_NUM:
        MOV     R7, A              ; 暫存查表得到的數字字型碼至 R7
        MOV     A, OP_MODE         ; 讀取目前的運算模式狀態
        JNZ     SAVE_AS_OP2        ; 若 OP_MODE 不為 0 (代表已選擇運算子)，則將此數字存為運算元 2

        ; 尚未選擇運算子 -> 存為運算元 1
        MOV     CURRENT_PAT, R7    ; 將字型碼存入 CURRENT_PAT 作為運算元 1
        MOV     P1, R7             ; 將運算元 1 顯示在七段顯示器上
        SJMP    RELEASE_AND_RET    ; 處理完畢，跳轉至等待按鍵放開

SAVE_AS_OP2:
        ; 已選擇運算子 -> 存為運算元 2
        MOV     OP2_PAT, R7        ; 將字型碼存入 OP2_PAT 作為運算元 2
        MOV     P1, R7             ; 將運算元 2 顯示在七段顯示器上
        SJMP    RELEASE_AND_RET    ; 處理完畢，跳轉至等待按鍵放開

; --- 運算子設定區段 ---
SET_AND:
        MOV     OP_MODE, #1        ; 將運算模式設為 1 (代表 AND)
        SJMP    RELEASE_AND_RET    ; 跳轉至等待按鍵放開

SET_OR:
        MOV     OP_MODE, #2        ; 將運算模式設為 2 (代表 OR)
        SJMP    RELEASE_AND_RET    ; 跳轉至等待按鍵放開

SET_NOT:
        MOV     OP_MODE, #3        ; 將運算模式設為 3 (代表 NOT)
        SJMP    RELEASE_AND_RET    ; 跳轉至等待按鍵放開

; --- 執行邏輯計算 (按下 Key E '=' 時觸發) ---
DO_CALC:
        MOV     A, OP_MODE         ; 載入目前的運算模式
        CJNE    A, #1, CALC_OR     ; 檢查是否為模式 1 (AND)，若不是則跳轉檢查 OR

        ; --- Case 1: 視覺 AND 運算 (交集：兩者皆亮才亮，否則暗) ---
        MOV     A, CURRENT_PAT     ; 載入運算元 1
        ORL     A, OP2_PAT         ; 【硬體巧思】共陽極 0 為亮、1 為暗。兩者皆 0 才能輸出 0，因此使用邏輯 ORL 達成視覺上的 AND
        SJMP    SHOW_RESULT        ; 計算完畢，跳轉至顯示結果

CALC_OR:
        CJNE    A, #2, CALC_NOT    ; 檢查是否為模式 2 (OR)，若不是則跳轉檢查 NOT

        ; --- Case 2: 視覺 OR 運算 (聯集：只要任一亮就亮) ---
        MOV     A, CURRENT_PAT     ; 載入運算元 1
        ANL     A, OP2_PAT         ; 【硬體巧思】共陽極 0 為亮。只要任一為 0 就輸出 0，因此使用邏輯 ANL 達成視覺上的 OR
        SJMP    SHOW_RESULT        ; 計算完畢，跳轉至顯示結果

CALC_NOT:
        CJNE    A, #3, RELEASE_AND_RET ; 檢查是否為模式 3 (NOT)，若都不是則視為誤按，直接跳轉等待放開

        ; --- Case 3: 視覺 NOT 運算 (反相：亮暗完全顛倒) ---
        MOV     A, CURRENT_PAT     ; 載入運算元 1
        CPL     A                  ; 將 A 內的所有位元進行反相處理 (0 變 1，1 變 0，含 DP 點)

SHOW_RESULT:
        MOV     CURRENT_PAT, A     ; 將運算結果存回 CURRENT_PAT (方便後續做連續運算)
        MOV     P1, A              ; 將計算後的邏輯結果圖案輸出至 P1 點亮顯示器
        MOV     OP_MODE, #0        ; 運算完成，重置運算模式為 0

RELEASE_AND_RET:
        CALL    WAIT_RELEASE       ; 呼叫等待放開副程式，防止長按按鈕導致重複觸發計算或輸入
        LJMP    SCAN_KEY           ; 徹底放開後，跳回主迴圈繼續掃描鍵盤

; --- 等待按鍵放開副程式 (確保使用者手指離開鍵盤) ---
WAIT_RELEASE:
        MOV     P2, #11110000B     ; 將 4 條列線全部強制輸出低電位 0 (P2.0~P2.3 = 0)
        MOV     A, P2              ; 讀取 P2 腳位的實際電位狀態
        ANL     A, #11110000B      ; 將低 4 位元遮蔽為 0，只保留高 4 位元 (管腳輸入狀態)
        CJNE    A, #11110000B, WAIT_RELEASE ; 若高 4 位元不全為 1 (代表還有按鍵壓著)，則卡在此處死迴圈等待
        CALL    DEBOUNCE           ; 確認放開後，呼叫防彈跳消除金屬接片彈回時的雜訊
        RET                        ; 返回主流程

; --- 防彈跳延遲副程式 (25 ms) ---
DEBOUNCE:
        MOV     R4, #50            ; 設定外層迴圈次數為 50 次
DE_500_US:
        MOV     R3, #250           ; 設定內層迴圈次數為 250 次
        DJNZ    R3, $              ; 內層原地空轉 (250 次 * 2 us = 500 us)
        DJNZ    R4, DE_500_US      ; 外層次數遞減 (50 次 * 500 us = 25 ms 總延遲)
        RET                        ; 返回主程式

; ==============================================================================
; 鍵盤對應字型碼表格 (共陽極七段顯示器：0 為亮，1 為暗。格式：a b c d e f g dp)
; ==============================================================================
KEY_TABLE:
        DB      10011111B          ; R0=0  -> 按鍵 '1' (顯示數字 1)
        DB      00100101B          ; R0=1  -> 按鍵 '2' (顯示數字 2)
        DB      00001101B          ; R0=2  -> 按鍵 '3' (顯示數字 3)
        DB      0FFH               ; R0=3  -> 按鍵 'A' (為功能鍵，回傳 0FFH 作為無顯示判定)
        DB      10011001B          ; R0=4  -> 按鍵 '4' (顯示數字 4)
        DB      01001001B          ; R0=5  -> 按鍵 '5' (顯示數字 5)
        DB      01000001B          ; R0=6  -> 按鍵 '6' (顯示數字 6)
        DB      0FFH               ; R0=7  -> 按鍵 'B' (為功能鍵，回傳 0FFH)
        DB      00011011B          ; R0=8  -> 按鍵 '7' (顯示數字 7)
        DB      00000001B          ; R0=9  -> 按鍵 '8' (顯示數字 8)
        DB      00001001B          ; R0=10 -> 按鍵 '9' (顯示數字 9)
        DB      0FFH               ; R0=11 -> 按鍵 'C' (為功能鍵，回傳 0FFH)
        DB      0FFH               ; R0=12 -> 按鍵 'F' (無定義功能，回傳 0FFH 忽略)
        DB      00000011B          ; R0=13 -> 按鍵 '0' (顯示數字 0)
        DB      0FFH               ; R0=14 -> 按鍵 'E' (為功能鍵 '='，回傳 0FFH)
        DB      0FFH               ; R0=15 -> 按鍵 'D' (無定義功能，回傳 0FFH 忽略)

        END                        ; 程式碼結束
