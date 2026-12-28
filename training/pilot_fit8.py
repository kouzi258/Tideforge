"""Matched neural action-value fit for base mobility.
Different actions and feature schema, the same optimizer as the factory experiment.
"""
import sys,os
import industry_fit8 as fit
import options8,navigation
def portable(m,x):
    return options8.scores(m,x,navigation.ARMS,navigation.FEATURES)
def main(name,sources):
    old=(fit.ARMS,fit.FEATURES,fit.scores)
    try:
        fit.ARMS,fit.FEATURES,fit.scores=navigation.ARMS,navigation.FEATURES,portable
        fit.main(name,sources)
    finally:
        fit.ARMS,fit.FEATURES,fit.scores=old
if __name__=='__main__':main(sys.argv[1],sys.argv[2:])
