# Függvényhívás a `Call` művelettel

A `twice` függvény összeadja a bemenetét önmagával. Indítsd el a **Keretlépést**, majd nézd meg a **Veremgráfot**. A hívott függvény bemenete az új keretben 7.

<CellLab example="Call" />

## Hol található a bemenet?

Kövesd a `Function.stack → ListNode.value → StackFrame.input` útvonalat. A verem a program gráfjának része. A veremnézetben ugyanazokat a sejteket látod, amelyeket a **Sejtböngészőben** is megnyithatsz.

A dupla háromszög a végéig futtat. A `Call` eredménye 14. A visszatéréskor a hívó kerete kerül ismét a verem tetejére.

Következő példa → [Rekurzió és faktoriális](./recursion.md)
