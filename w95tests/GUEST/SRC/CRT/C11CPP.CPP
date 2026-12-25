/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C++ and links a normal C runtime.
 */

#include <stdio.h>

/* A tiny C++ fixture: constructor, virtual method, new and delete. It reports
 * itself with printf rather than the C reporter, to avoid C/C++ linkage. */

class Greeter
{
public:
    Greeter(int base) : total(base)
    {
    }
    virtual ~Greeter()
    {
    }
    virtual int add(int value)
    {
        return total + value;
    }

private:
    int total;
};

int main(void)
{
    Greeter *greeter = new Greeter(40);
    int result = greeter->add(2);

    delete greeter;
    if (result == 42) {
        printf("W95T|C11CPP|PASS|result=%d\n", result);
        return 0;
    }
    printf("W95T|C11CPP|FAIL|check=1|reason=result|result=%d\n", result);
    return 1;
}
