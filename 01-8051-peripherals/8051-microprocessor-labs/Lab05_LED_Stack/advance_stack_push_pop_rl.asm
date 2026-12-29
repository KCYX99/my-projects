
; RESET VECTOR
        ORG     0000H               ; 程式從記憶體位址 0000H 開始執行
        LJMP    MAIN                ; 長跳轉至主程式 MAIN

; MAIN PROGRAM
        ORG     0030H               ; 主程式從 0030H 開始
MAIN:
        MOV     SP, #30H            ; 初始化堆疊指標 (Stack Pointer) 為 30H
        MOV     P1, #0FFH           ; 將 P1 設為全 1 (高電位)，配置為輸入埠以讀取按鈕
        MOV     P2, #11111110B      ; 初始 LED 狀態：點亮最右邊的 LED (P2.0 = 0，共陽極)

; MAIN LOOP
MAIN_LOOP:
        ; 檢查 PUSH 按鈕
        JNB     P1.0, PUSH_BUTTON   ; 檢查 P1.0，若為低電位 (按下) 則跳轉至 PUSH_BUTTON
        
        ; 檢查 POP 按鈕
        JNB     P1.1, POP_BUTTON    ; 檢查 P1.1，若為低電位 (按下) 則跳轉至 POP_BUTTON
        
        ; 檢查 ROTATE 按鈕
        JNB     P1.2, ROTATE_BUTTON ; 檢查 P1.2，若為低電位 (按下) 則跳轉至 ROTATE_BUTTON
        
        ; 繼續檢查迴圈
        SJMP    MAIN_LOOP           ; 若都沒按下，跳回 MAIN_LOOP 繼續無窮迴圈檢查

; ========================================
; PUSH BUTTON (推入堆疊並多亮一顆燈)
; ========================================
PUSH_BUTTON:
        CALL    DEBOUNCE            ; 呼叫防彈跳副程式，消除按鍵金屬雜訊
        JB      P1.0, WAIT_PUSH_RELEASE ; 再次檢查，若已彈回高電位 (假觸發)，跳轉等待放開
        
        PUSH    0A0H                ; 【關鍵】將當前 P2 埠的實際狀態 (P2 暫存器位址為 A0H) 壓入堆疊保存
        CALL    NEXT_PATTERN        ; 呼叫副程式，計算並顯示「向左多亮一顆」的新圖案
        SJMP    WAIT_PUSH_RELEASE   ; 執行完畢，跳轉至迴圈等待按鈕放開

; ========================================
; POP BUTTON (從堆疊彈出上一步的燈號)
; ========================================
POP_BUTTON:
        CALL    DEBOUNCE            ; 呼叫防彈跳副程式
        JB      P1.1, WAIT_POP_RELEASE ; 再次檢查，若為假觸發則跳轉等待放開
        
        MOV     A, SP               ; 讀取當前的堆疊指標 (SP) 數值至累加器 A
        CJNE    A, #30H, DO_POP     ; 檢查堆疊是否為空 (SP 是否等於初始值 30H)。不為空則跳至 DO_POP 執行
        SJMP    WAIT_POP_RELEASE    ; 若堆疊為空，忽略此次 POP 動作 (防止抓到垃圾值)，跳轉等待放開

DO_POP:
        POP     0A0H                ; 【關鍵】從堆疊彈出上一步儲存的狀態，直接覆寫回 P2 埠 (位址 A0H) 復原畫面
        SJMP    WAIT_POP_RELEASE    ; 執行完畢，跳轉至迴圈等待按鈕放開

; ========================================
; ROTATE BUTTON (整體燈號向左旋轉)
; ========================================
ROTATE_BUTTON:
        CALL    DEBOUNCE            ; 呼叫防彈跳副程式
        JB      P1.2, WAIT_ROTATE_RELEASE ; 再次檢查，若為假觸發則跳轉等待放開
        
        MOV     A, P2               ; 將當前的 LED 顯示圖案讀入累加器 A
        RL      A                   ; 將圖案整體向左旋轉 1 位元
        MOV     P2, A               ; 將旋轉後的新圖案輸出回 P2 埠
        SJMP    WAIT_ROTATE_RELEASE ; 執行完畢，跳轉至迴圈等待按鈕放開

; ========================================
; NEXT PATTERN (計算多亮一顆燈的圖案)
; ========================================
NEXT_PATTERN:
        MOV     A, P2               ; 將當前 LED 圖案讀入 A
        CJNE    A, #00H, CALC_NEXT  ; 檢查是否「8 顆 LED 已全亮」(00H)。若還沒全亮，跳至 CALC_NEXT
        MOV     P2, #11111110B      ; 若已全亮，強制重置回初始狀態 (僅亮最右邊一顆)
        RET                         ; 返回呼叫點

CALC_NEXT:
        MOV     B, A                ; 將當前圖案暫存於 B 暫存器
        RL      A                   ; 將圖案向左旋轉 1 位元 (將低電位 0 往左推一格)
        ANL     A, B                ; 將旋轉後的圖案與原圖案做 AND 邏輯運算 (0 AND 任何數皆為 0，藉此多亮一顆)
        MOV     P2, A               ; 將計算好的新圖案輸出更新至 P2 埠
        RET                         ; 返回呼叫點

; ========================================
; BUTTON RELEASE WAITERS (等待按鍵放開)
; ========================================
WAIT_PUSH_RELEASE:
        JNB     P1.0, WAIT_PUSH_RELEASE ; 若 P1.0 仍為 0 (手壓著沒放)，則原地死迴圈等待
        CALL    DEBOUNCE                ; 放開後，呼叫防彈跳消除金屬接片彈回雜訊
        LJMP    MAIN_LOOP               ; 使用長跳轉回到主迴圈 (防止短跳轉 SJMP 距離不夠發生編譯錯誤)

WAIT_POP_RELEASE:
        JNB     P1.1, WAIT_POP_RELEASE  ; 若 P1.1 仍為 0 (手壓著沒放)，則原地等待
        CALL    DEBOUNCE                ; 呼叫防彈跳消除放開雜訊
        LJMP    MAIN_LOOP               ; 回到主迴圈

WAIT_ROTATE_RELEASE:
        JNB     P1.2, WAIT_ROTATE_RELEASE ; 若 P1.2 仍為 0 (手壓著沒放)，則原地等待
        CALL    DEBOUNCE                ; 呼叫防彈跳消除放開雜訊
        LJMP    MAIN_LOOP               ; 回到主迴圈

; ========================================
; DEBOUNCE (軟體防彈跳延遲)
; ========================================
DEBOUNCE:
        MOV     R7, #20             ; 設定外層迴圈計數器為 20 次
DEBOUNCE_OUTER:
        MOV     R6, #255            ; 設定內層迴圈計數器為 255 次
DEBOUNCE_INNER:
        DJNZ    R6, DEBOUNCE_INNER  ; 內層原地空轉消耗時間
        DJNZ    R7, DEBOUNCE_OUTER  ; 內層跑完後外層遞減
        RET                         ; 雙層延遲結束，返回呼叫點

        END                         ; 程式碼結束
