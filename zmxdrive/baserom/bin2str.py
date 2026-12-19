#!/usr/bin/python3

import sys
from os.path import getsize

if __name__ == "__main__":
    arg = len(sys.argv)
    start = 0
    if (arg == 1):
        print ("bin2src binary file to \"\\hh...\\hh\" style output")
    else:
        if arg > 2:
            start = int(sys.argv[2])
        if arg > 3:
            size = int(sys.argv[3])
        else:
            size = getsize(sys.argv[1])        
        f = open(sys.argv[1], "rb")
        if not f:
            print("no file")
            exit()
        print("\"", end='')
        if start > 0:
            f.seek(start)
        for b in f.read(size):
            print("\\x%02x" % b, end='')
        print("\"")
        
     
